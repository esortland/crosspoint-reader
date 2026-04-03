#include "TxtReaderActivity.h"

#include <BenchmarkManager.h>
#include <FontCacheManager.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Serialization.h>
#include <Utf8.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "MappedInputManager.h"
#include "ReaderBookProfileSettingsActivity.h"
#include "ReaderBookmarkSelectionActivity.h"
#include "ReaderStatsActivity.h"
#include "ReaderUtils.h"
#include "RecentBooksStore.h"
#include "TxtReaderMenuActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr size_t CHUNK_SIZE = 8 * 1024;  // 8KB chunk for reading
constexpr unsigned long minManualPageTurnMs = 250;
constexpr unsigned long maxManualPageTurnMs = 30UL * 60UL * 1000UL;
// Cache file magic and version
constexpr uint32_t CACHE_MAGIC = 0x54585449;  // "TXTI"
constexpr uint8_t CACHE_VERSION = 2;          // Increment when cache format changes

size_t clampToUtf8Boundary(const std::string& text, const size_t start, const size_t candidateEnd, const size_t limit) {
  size_t end = std::min(candidateEnd, limit);
  if (end >= limit) {
    return limit;
  }
  while (end > start && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
    end--;
  }
  if (end == start) {
    end = std::min(start + 1, limit);
    while (end < limit && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) {
      end++;
    }
  }
  return end;
}

size_t nextUtf8Boundary(const std::string& text, const size_t pos, const size_t limit) {
  size_t next = std::min(pos + 1, limit);
  while (next < limit && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) {
    next++;
  }
  return next;
}

std::string formatDurationMs(unsigned long durationMs) {
  if (durationMs < 60UL * 1000UL) {
    const unsigned long seconds = std::max(1UL, durationMs / 1000UL);
    return std::to_string(seconds) + "s";
  }

  const unsigned long totalMinutes = durationMs / (60UL * 1000UL);
  if (totalMinutes < 60UL) {
    return std::to_string(totalMinutes) + "m";
  }

  const unsigned long hours = totalMinutes / 60UL;
  const unsigned long minutes = totalMinutes % 60UL;
  if (minutes == 0) {
    return std::to_string(hours) + "h";
  }
  return std::to_string(hours) + "h " + std::to_string(minutes) + "m";
}
}  // namespace

void TxtReaderActivity::onEnter() {
  Activity::onEnter();

  if (!txt) {
    return;
  }

  // Reuse one 8 KB page buffer for the activity lifetime to avoid heap churn
  // from per-page malloc/free in the hot read path.
  pageReadBuffer = static_cast<uint8_t*>(malloc(CHUNK_SIZE + 1));
  if (!pageReadBuffer) {
    LOG_ERR("TRS", "Failed to allocate page buffer: %zu bytes", CHUNK_SIZE + 1);
    return;
  }

  globalSettingsSnapshot.captureCurrent();
  hasGlobalSettingsSnapshot = true;

  txt->setupCacheDir();
  ReaderBookStateStore::load(txt->getCachePath(), readerBookState);
  applyBookProfileIfNeeded();

  ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);

  // Save current txt as last opened file and add to recent books
  auto filePath = txt->getPath();
  auto fileName = filePath.substr(filePath.rfind('/') + 1);
  APP_STATE.openEpubPath = filePath;
  APP_STATE.saveToFile();
  RECENT_BOOKS.addBook(filePath, fileName, "", "");

  // Trigger first update
  requestUpdate();
}

void TxtReaderActivity::onExit() {
  if (txt) {
    persistProgressIfNeeded(true);
  }
  Activity::onExit();

  // Reset orientation back to portrait for the rest of the UI
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);

  pageOffsets.clear();
  currentPageLines.clear();
  APP_STATE.readerActivityLoadCount = 0;
  APP_STATE.saveToFile();
  txt.reset();
  if (pageReadBuffer) {
    free(pageReadBuffer);
    pageReadBuffer = nullptr;
  }
  restoreGlobalSettingsSnapshot();
}

void TxtReaderActivity::loop() {
  if (initialized) {
    persistProgressIfNeeded();
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    int bookProgressPercent = 0;
    if (totalPages > 0) {
      bookProgressPercent = static_cast<int>(((currentPage + 1) * 100.0f) / totalPages);
      if (bookProgressPercent < 0) {
        bookProgressPercent = 0;
      } else if (bookProgressPercent > 100) {
        bookProgressPercent = 100;
      }
    }
    startActivityForResult(std::make_unique<TxtReaderMenuActivity>(
                               renderer, mappedInput, txt->getTitle(), currentPage + 1, totalPages, bookProgressPercent,
                               SETTINGS.orientation, readerBookState.profile.enabled),
                           [this](const ActivityResult& result) {
                             const auto& menu = std::get<MenuResult>(result.data);
                             if (SETTINGS.orientation != menu.orientation) {
                               SETTINGS.orientation = menu.orientation;
                               if (readerBookState.profile.enabled) {
                                 readerBookState.profile.settings.orientation = menu.orientation;
                                 persistReaderState();
                               } else {
                                 SETTINGS.saveToFile();
                               }
                               ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
                               initialized = false;
                             }

                             if (!result.isCancelled) {
                               onReaderMenuConfirm(menu.action);
                             }
                           });
    return;
  }

  // Long press BACK (1s+) goes to file selection
  if (mappedInput.isPressed(MappedInputManager::Button::Back) && mappedInput.getHeldTime() >= ReaderUtils::GO_HOME_MS) {
    activityManager.goToFileBrowser(txt ? txt->getPath() : "");
    return;
  }

  // Short press BACK goes directly to home
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) &&
      mappedInput.getHeldTime() < ReaderUtils::GO_HOME_MS) {
    onGoHome();
    return;
  }

  auto [prevTriggered, nextTriggered] = ReaderUtils::detectPageTurn(mappedInput);
  if (!prevTriggered && !nextTriggered) {
    return;
  }

  if (prevTriggered && currentPage > 0) {
    recordManualPageTurn();
    currentPage--;
    requestUpdate();
  } else if (nextTriggered && currentPage < totalPages - 1) {
    recordManualPageTurn();
    currentPage++;
    requestUpdate();
  }
}

void TxtReaderActivity::initializeReader() {
  if (initialized) {
    return;
  }

  // Store current settings for cache validation
  cachedFontId = SETTINGS.getReaderFontId();
  cachedScreenMargin = SETTINGS.screenMargin;
  cachedParagraphAlignment = SETTINGS.paragraphAlignment;

  // Calculate viewport dimensions
  renderer.getOrientedViewableTRBL(&cachedOrientedMarginTop, &cachedOrientedMarginRight, &cachedOrientedMarginBottom,
                                   &cachedOrientedMarginLeft);
  cachedOrientedMarginTop += cachedScreenMargin;
  cachedOrientedMarginLeft += cachedScreenMargin;
  cachedOrientedMarginRight += cachedScreenMargin;
  cachedOrientedMarginBottom +=
      std::max(cachedScreenMargin, static_cast<uint8_t>(UITheme::getInstance().getStatusBarHeight()));

  viewportWidth = renderer.getScreenWidth() - cachedOrientedMarginLeft - cachedOrientedMarginRight;
  const int viewportHeight = renderer.getScreenHeight() - cachedOrientedMarginTop - cachedOrientedMarginBottom;
  const int lineHeight = renderer.getLineHeight(cachedFontId);

  linesPerPage = viewportHeight / lineHeight;
  if (linesPerPage < 1) linesPerPage = 1;

  LOG_DBG("TRS", "Viewport: %dx%d, lines per page: %d", viewportWidth, viewportHeight, linesPerPage);

  // Try to load cached page index first
  if (!loadPageIndexCache()) {
    // Cache not found, build page index
    buildPageIndex();
    // Save to cache for next time
    savePageIndexCache();
  }

  // Load saved progress
  loadProgress();
  progressDebouncer.reset(currentProgressSnapshot(), millis());

  initialized = true;
}

void TxtReaderActivity::buildPageIndex() {
  pageOffsets.clear();
  const size_t fileSize = txt->getFileSize();
  const size_t estimatedPages = std::min<size_t>((fileSize / 1024) + 1, 1024);
  pageOffsets.reserve(std::max<size_t>(32, estimatedPages));
  pageOffsets.push_back(0);  // First page starts at offset 0

  size_t offset = 0;

  LOG_DBG("TRS", "Building page index for %zu bytes...", fileSize);

  const Rect popupRect = GUI.drawPopup(renderer, tr(STR_INDEXING));
  int lastProgress = -1;
  GUI.fillPopupProgress(renderer, popupRect, 0);

  while (offset < fileSize) {
    std::vector<std::string> tempLines;
    tempLines.reserve(linesPerPage);
    size_t nextOffset = offset;

    if (!loadPageAtOffset(offset, tempLines, nextOffset)) {
      break;
    }

    if (nextOffset <= offset) {
      // No progress made, avoid infinite loop
      break;
    }

    offset = nextOffset;
    if (offset < fileSize) {
      pageOffsets.push_back(offset);
    }

    const int progress = fileSize > 0 ? static_cast<int>((static_cast<uint64_t>(offset) * 100ULL) / fileSize) : 100;
    if (progress != lastProgress) {
      GUI.fillPopupProgress(renderer, popupRect, progress);
      lastProgress = progress;
    }

    // Yield to other tasks periodically
    if (pageOffsets.size() % 20 == 0) {
      vTaskDelay(1);
    }
  }

  if (lastProgress != 100) {
    GUI.fillPopupProgress(renderer, popupRect, 100);
  }

  totalPages = pageOffsets.size();
  LOG_DBG("TRS", "Built page index: %d pages", totalPages);
}

bool TxtReaderActivity::loadPageAtOffset(size_t offset, std::vector<std::string>& outLines, size_t& nextOffset) {
  outLines.clear();
  if (outLines.capacity() < static_cast<size_t>(linesPerPage)) {
    outLines.reserve(linesPerPage);
  }
  const size_t fileSize = txt->getFileSize();

  if (offset >= fileSize) {
    return false;
  }

  // Read a chunk from file
  if (!pageReadBuffer) {
    LOG_ERR("TRS", "Page buffer unavailable");
    return false;
  }
  size_t chunkSize = std::min(CHUNK_SIZE, fileSize - offset);

  if (!txt->readContent(pageReadBuffer, offset, chunkSize)) {
    return false;
  }
  pageReadBuffer[chunkSize] = '\0';

  // Parse lines from buffer
  size_t pos = 0;

  while (pos < chunkSize && static_cast<int>(outLines.size()) < linesPerPage) {
    // Find end of line
    size_t lineEnd = pos;
    while (lineEnd < chunkSize && pageReadBuffer[lineEnd] != '\n') {
      lineEnd++;
    }

    // Check if we have a complete line
    bool lineComplete = (lineEnd < chunkSize) || (offset + lineEnd >= fileSize);

    if (!lineComplete && static_cast<int>(outLines.size()) > 0) {
      // Incomplete line and we already have some lines, stop here
      break;
    }

    // Calculate the actual length of line content in the buffer (excluding newline)
    size_t lineContentLen = lineEnd - pos;

    // Check for carriage return
    bool hasCR = (lineContentLen > 0 && pageReadBuffer[pos + lineContentLen - 1] == '\r');
    size_t displayLen = hasCR ? lineContentLen - 1 : lineContentLen;

    // Extract line content for display (without CR/LF)
    std::string line(reinterpret_cast<char*>(pageReadBuffer + pos), displayLen);
    std::string measuredText;
    measuredText.reserve(displayLen);

    // Track position within this source line (in bytes from pos)
    size_t lineBytePos = 0;

    // Word wrap if needed
    while (!line.empty() && static_cast<int>(outLines.size()) < linesPerPage) {
      const int lineWidth = renderer.getTextWidth(cachedFontId, line.c_str());

      if (lineWidth <= viewportWidth) {
        outLines.push_back(line);
        lineBytePos = displayLen;  // Consumed entire display content
        line.clear();
        break;
      }

      size_t low = 1;
      size_t high = line.size();
      size_t bestFit = 0;
      while (low <= high) {
        const size_t midpoint = low + (high - low) / 2;
        const size_t candidateEnd = clampToUtf8Boundary(line, 0, midpoint, line.size());
        measuredText.assign(line, 0, candidateEnd);
        if (renderer.getTextWidth(cachedFontId, measuredText.c_str()) <= viewportWidth) {
          bestFit = candidateEnd;
          low = midpoint + 1;
        } else {
          if (midpoint == 0) {
            break;
          }
          high = midpoint - 1;
        }
      }

      size_t breakPos = bestFit;
      if (breakPos > 0) {
        const size_t spacePos = line.rfind(' ', breakPos - 1);
        if (spacePos != std::string::npos && spacePos > 0) {
          breakPos = spacePos;
        }
      }

      if (breakPos == 0) {
        breakPos = nextUtf8Boundary(line, 0, line.size());
      }
      outLines.push_back(line.substr(0, breakPos));

      // Skip space at break point
      size_t skipChars = breakPos;
      if (breakPos < line.length() && line[breakPos] == ' ') {
        skipChars++;
      }
      lineBytePos += skipChars;
      line = line.substr(skipChars);
    }

    // Determine how much of the source buffer we consumed
    if (line.empty()) {
      // Fully consumed this source line, move past the newline
      pos = lineEnd + 1;
    } else {
      // Partially consumed - page is full mid-line
      // Move pos to where we stopped in the line (NOT past the line)
      pos = pos + lineBytePos;
      break;
    }
  }

  // Ensure we make progress even if calculations go wrong
  if (pos == 0 && !outLines.empty()) {
    // Fallback: at minimum, consume something to avoid infinite loop
    pos = 1;
  }

  nextOffset = offset + pos;

  // Make sure we don't go past the file
  if (nextOffset > fileSize) {
    nextOffset = fileSize;
  }

  return !outLines.empty();
}

void TxtReaderActivity::render(RenderLock&&) {
  if (!txt) {
    return;
  }

  // Initialize reader if not done
  if (!initialized) {
    initializeReader();
  }

  if (pageOffsets.empty()) {
    renderer.clearScreen();
    renderer.drawCenteredText(UI_12_FONT_ID, 300, tr(STR_EMPTY_FILE), true, EpdFontFamily::BOLD);
    renderer.displayBuffer();
    return;
  }

  // Bounds check
  if (currentPage < 0) currentPage = 0;
  if (currentPage >= totalPages) currentPage = totalPages - 1;

  // Load current page content
  size_t offset = pageOffsets[currentPage];
  size_t nextOffset;
  currentPageLines.clear();
  loadPageAtOffset(offset, currentPageLines, nextOffset);

  renderer.clearScreen();
  renderPage();

  progressDebouncer.observe(currentProgressSnapshot());
  persistProgressIfNeeded();
}

void TxtReaderActivity::renderPage() {
  const int lineHeight = renderer.getLineHeight(cachedFontId);
  const int contentWidth = viewportWidth;

  // Render text lines with alignment
  auto renderLines = [&]() {
    int y = cachedOrientedMarginTop;
    for (const auto& line : currentPageLines) {
      if (!line.empty()) {
        int x = cachedOrientedMarginLeft;

        // Apply text alignment
        switch (cachedParagraphAlignment) {
          case CrossPointSettings::LEFT_ALIGN:
          default:
            // x already set to left margin
            break;
          case CrossPointSettings::CENTER_ALIGN: {
            int textWidth = renderer.getTextWidth(cachedFontId, line.c_str());
            x = cachedOrientedMarginLeft + (contentWidth - textWidth) / 2;
            break;
          }
          case CrossPointSettings::RIGHT_ALIGN: {
            int textWidth = renderer.getTextWidth(cachedFontId, line.c_str());
            x = cachedOrientedMarginLeft + contentWidth - textWidth;
            break;
          }
          case CrossPointSettings::JUSTIFIED:
            // For plain text, justified is treated as left-aligned
            // (true justification would require word spacing adjustments)
            break;
        }

        renderer.drawText(cachedFontId, x, y, line.c_str());
      }
      y += lineHeight;
    }
  };

  // Font prewarm: scan pass accumulates text, then prewarm, then real render
  auto* fcm = renderer.getFontCacheManager();
  auto scope = fcm->createPrewarmScope();
  renderLines();  // scan pass — text accumulated, no drawing
  scope.endScanAndPrewarm();

  // BW rendering
  renderLines();
  renderStatusBar();

  BENCHMARK.noteScenarioMetadata("render_path", SETTINGS.textAntiAliasing ? "text_aa" : "bw");
  BENCHMARK.noteScenarioMetadata("refresh_policy", "refresh_cycle");
  BENCHMARK.noteScenarioMetadata("content_class", "text");
  ReaderUtils::displayWithRefreshCycle(renderer, pagesUntilFullRefresh);

  if (SETTINGS.textAntiAliasing) {
    ReaderUtils::renderAntiAliased(renderer, [&renderLines]() { renderLines(); });
  }
  // scope destructor clears font cache via FontCacheManager
}

void TxtReaderActivity::renderStatusBar() const {
  const float progress = totalPages > 0 ? (currentPage + 1) * 100.0f / totalPages : 0;
  std::string title;
  if (SETTINGS.statusBarTitle != CrossPointSettings::STATUS_BAR_TITLE::HIDE_TITLE) {
    title = txt->getTitle();
  }
  GUI.drawStatusBar(renderer, progress, currentPage + 1, totalPages, title);
}

bool TxtReaderActivity::saveProgress() const {
  FsFile f;
  if (Storage.openFileForWrite("TRS", txt->getCachePath() + "/progress.bin", f)) {
    uint8_t data[4];
    data[0] = currentPage & 0xFF;
    data[1] = (currentPage >> 8) & 0xFF;
    data[2] = 0;
    data[3] = 0;
    f.write(data, 4);
    f.close();
    LOG_DBG("TRS", "Progress saved: page %d/%d", currentPage, totalPages);
    return true;
  }
  LOG_ERR("TRS", "Could not save progress!");
  return false;
}

ReaderProgressSnapshot TxtReaderActivity::currentProgressSnapshot() const {
  return {.chapterIndex = 0, .pageNumber = currentPage, .pageCount = totalPages};
}

bool TxtReaderActivity::persistProgressIfNeeded(const bool force) {
  if (!txt || !initialized) {
    return false;
  }

  const ReaderProgressSnapshot snapshot = currentProgressSnapshot();
  const unsigned long nowMs = millis();
  if (!progressDebouncer.needsPersist(nowMs, force)) {
    return false;
  }

  if (!saveProgress()) {
    return false;
  }

  progressDebouncer.markPersisted(snapshot, nowMs);
  return true;
}

void TxtReaderActivity::loadProgress() {
  FsFile f;
  if (Storage.openFileForRead("TRS", txt->getCachePath() + "/progress.bin", f)) {
    uint8_t data[4];
    if (f.read(data, 4) == 4) {
      currentPage = data[0] + (data[1] << 8);
      if (currentPage >= totalPages) {
        currentPage = totalPages - 1;
      }
      if (currentPage < 0) {
        currentPage = 0;
      }
      LOG_DBG("TRS", "Loaded progress: page %d/%d", currentPage, totalPages);
    }
    f.close();
  }
}

bool TxtReaderActivity::persistReaderState() const {
  if (!txt) {
    return false;
  }
  return ReaderBookStateStore::save(txt->getCachePath(), readerBookState);
}

void TxtReaderActivity::applyBookProfileIfNeeded() { readerBookState.profile.applyToCurrentSettings(); }

void TxtReaderActivity::restoreGlobalSettingsSnapshot() {
  if (!hasGlobalSettingsSnapshot) {
    return;
  }
  globalSettingsSnapshot.apply();
}

void TxtReaderActivity::recordManualPageTurn() {
  const unsigned long now = millis();
  if (lastManualPageTurnAt != 0) {
    const unsigned long delta = now - lastManualPageTurnAt;
    if (delta >= minManualPageTurnMs && delta <= maxManualPageTurnMs) {
      if (manualPageTurnSamples == 0) {
        averageManualPageTurnMs = static_cast<float>(delta);
      } else {
        averageManualPageTurnMs = averageManualPageTurnMs * 0.75f + static_cast<float>(delta) * 0.25f;
      }
      if (manualPageTurnSamples < UINT16_MAX) {
        manualPageTurnSamples++;
      }
    }
  }
  lastManualPageTurnAt = now;
}

std::string TxtReaderActivity::buildBookmarkLabel() const {
  const auto nonEmpty = std::find_if(currentPageLines.begin(), currentPageLines.end(),
                                     [](const std::string& line) { return !line.empty(); });
  if (nonEmpty != currentPageLines.end()) {
    return *nonEmpty;
  }
  return std::string(tr(STR_PAGE_LABEL)) + " " + std::to_string(currentPage + 1);
}

void TxtReaderActivity::captureBookmark() {
  auto existing = std::find_if(readerBookState.bookmarks.begin(), readerBookState.bookmarks.end(),
                               [this](const ReaderBookmark& bookmark) {
                                 return bookmark.chapterIndex == 0 && bookmark.pageNumber == currentPage;
                               });

  ReaderBookmark bookmark{0, static_cast<uint16_t>(currentPage), buildBookmarkLabel()};
  if (existing != readerBookState.bookmarks.end()) {
    *existing = bookmark;
    if (existing != readerBookState.bookmarks.begin()) {
      std::rotate(readerBookState.bookmarks.begin(), existing, existing + 1);
    }
  } else {
    readerBookState.bookmarks.insert(readerBookState.bookmarks.begin(), std::move(bookmark));
    if (readerBookState.bookmarks.size() > ReaderBookStateStore::MAX_BOOKMARKS) {
      readerBookState.bookmarks.resize(ReaderBookStateStore::MAX_BOOKMARKS);
    }
  }

  persistReaderState();
  requestUpdate();
}

void TxtReaderActivity::openBookmarks() {
  std::vector<ReaderBookmarkListItem> items;
  items.reserve(readerBookState.bookmarks.size());
  std::transform(readerBookState.bookmarks.begin(), readerBookState.bookmarks.end(), std::back_inserter(items),
                 [](const ReaderBookmark& bookmark) {
                   return ReaderBookmarkListItem{
                       bookmark.label,
                       std::string(tr(STR_PAGE_LABEL)) + " " + std::to_string(bookmark.pageNumber + 1),
                       0,
                       bookmark.pageNumber,
                   };
                 });

  startActivityForResult(
      std::make_unique<ReaderBookmarkSelectionActivity>(renderer, mappedInput, tr(STR_BOOKMARKS), std::move(items)),
      [this](const ActivityResult& result) {
        if (!result.isCancelled) {
          currentPage = std::get<BookmarkJumpResult>(result.data).page;
          requestUpdate();
        } else {
          requestUpdate();
        }
      });
}

void TxtReaderActivity::openBookProfileSettings() {
  ReaderSettingsSnapshot initialSettings = readerBookState.profile.settings;
  if (!readerBookState.profile.enabled) {
    initialSettings.captureCurrent();
  }
  startActivityForResult(std::make_unique<ReaderBookProfileSettingsActivity>(
                             renderer, mappedInput, readerBookState.profile.enabled, initialSettings),
                         [this](const ActivityResult& result) {
                           if (!result.isCancelled) {
                             applyBookProfileSettings(std::get<BookProfileSettingsResult>(result.data));
                           } else {
                             requestUpdate();
                           }
                         });
}

void TxtReaderActivity::applyBookProfileSettings(const BookProfileSettingsResult& result) {
  readerBookState.profile.enabled = result.enabled;
  readerBookState.profile.settings.orientation = result.orientation;
  readerBookState.profile.settings.fontFamily = result.fontFamily;
  readerBookState.profile.settings.fontSize = result.fontSize;
  readerBookState.profile.settings.lineSpacing = result.lineSpacing;
  readerBookState.profile.settings.paragraphAlignment = result.paragraphAlignment;
  readerBookState.profile.settings.extraParagraphSpacing = result.extraParagraphSpacing;
  readerBookState.profile.settings.screenMargin = result.screenMargin;
  readerBookState.profile.settings.hyphenationEnabled = result.hyphenationEnabled;
  readerBookState.profile.settings.embeddedStyle = result.embeddedStyle;
  readerBookState.profile.settings.textAntiAliasing = result.textAntiAliasing;
  readerBookState.profile.settings.imageRendering = result.imageRendering;
  persistReaderState();

  if (readerBookState.profile.enabled) {
    readerBookState.profile.settings.apply();
  } else {
    restoreGlobalSettingsSnapshot();
  }

  ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
  initialized = false;
  requestUpdate();
}

void TxtReaderActivity::showReadingStats() {
  std::vector<std::string> lines;
  lines.reserve(2);

  if (averageManualPageTurnMs <= 0.0f || manualPageTurnSamples == 0) {
    lines.push_back(tr(STR_ETA_NOT_READY));
  } else {
    const int remainingPages = std::max(0, totalPages - (currentPage + 1));
    const unsigned long etaMs =
        static_cast<unsigned long>(averageManualPageTurnMs * static_cast<float>(remainingPages));
    lines.push_back(std::string(tr(STR_BOOK_ETA)) + ": " + formatDurationMs(etaMs));
    lines.push_back(std::string(tr(STR_READING_PACE)) + ": " +
                    formatDurationMs(static_cast<unsigned long>(averageManualPageTurnMs)) + "/" + tr(STR_PAGE_LABEL));
  }

  startActivityForResult(
      std::make_unique<ReaderStatsActivity>(renderer, mappedInput, tr(STR_READING_STATS), std::move(lines)),
      [this](const ActivityResult&) { requestUpdate(); });
}

void TxtReaderActivity::onReaderMenuConfirm(const int actionValue) {
  switch (static_cast<TxtReaderMenuActivity::MenuAction>(actionValue)) {
    case TxtReaderMenuActivity::MenuAction::ROTATE_SCREEN:
      requestUpdate();
      break;
    case TxtReaderMenuActivity::MenuAction::ADD_BOOKMARK:
      captureBookmark();
      break;
    case TxtReaderMenuActivity::MenuAction::BOOKMARKS:
      openBookmarks();
      break;
    case TxtReaderMenuActivity::MenuAction::READING_STATS:
      showReadingStats();
      break;
    case TxtReaderMenuActivity::MenuAction::TOGGLE_BOOK_PROFILE:
      openBookProfileSettings();
      break;
    case TxtReaderMenuActivity::MenuAction::GO_HOME:
      onGoHome();
      break;
  }
}

bool TxtReaderActivity::loadPageIndexCache() {
  // Cache file format (using serialization module):
  // - uint32_t: magic "TXTI"
  // - uint8_t: cache version
  // - uint32_t: file size (to validate cache)
  // - int32_t: viewport width
  // - int32_t: lines per page
  // - int32_t: font ID (to invalidate cache on font change)
  // - int32_t: screen margin (to invalidate cache on margin change)
  // - uint8_t: paragraph alignment (to invalidate cache on alignment change)
  // - uint32_t: total pages count
  // - N * uint32_t: page offsets

  std::string cachePath = txt->getCachePath() + "/index.bin";
  FsFile f;
  if (!Storage.openFileForRead("TRS", cachePath, f)) {
    LOG_DBG("TRS", "No page index cache found");
    return false;
  }

  // Read and validate header using serialization module
  uint32_t magic;
  serialization::readPod(f, magic);
  if (magic != CACHE_MAGIC) {
    LOG_DBG("TRS", "Cache magic mismatch, rebuilding");
    f.close();
    return false;
  }

  uint8_t version;
  serialization::readPod(f, version);
  if (version != CACHE_VERSION) {
    LOG_DBG("TRS", "Cache version mismatch (%d != %d), rebuilding", version, CACHE_VERSION);
    f.close();
    return false;
  }

  uint32_t fileSize;
  serialization::readPod(f, fileSize);
  if (fileSize != txt->getFileSize()) {
    LOG_DBG("TRS", "Cache file size mismatch, rebuilding");
    f.close();
    return false;
  }

  int32_t cachedWidth;
  serialization::readPod(f, cachedWidth);
  if (cachedWidth != viewportWidth) {
    LOG_DBG("TRS", "Cache viewport width mismatch, rebuilding");
    f.close();
    return false;
  }

  int32_t cachedLines;
  serialization::readPod(f, cachedLines);
  if (cachedLines != linesPerPage) {
    LOG_DBG("TRS", "Cache lines per page mismatch, rebuilding");
    f.close();
    return false;
  }

  int32_t fontId;
  serialization::readPod(f, fontId);
  if (fontId != cachedFontId) {
    LOG_DBG("TRS", "Cache font ID mismatch (%d != %d), rebuilding", fontId, cachedFontId);
    f.close();
    return false;
  }

  int32_t margin;
  serialization::readPod(f, margin);
  if (margin != cachedScreenMargin) {
    LOG_DBG("TRS", "Cache screen margin mismatch, rebuilding");
    f.close();
    return false;
  }

  uint8_t alignment;
  serialization::readPod(f, alignment);
  if (alignment != cachedParagraphAlignment) {
    LOG_DBG("TRS", "Cache paragraph alignment mismatch, rebuilding");
    f.close();
    return false;
  }

  uint32_t numPages;
  serialization::readPod(f, numPages);

  // Read page offsets
  pageOffsets.clear();
  pageOffsets.reserve(numPages);

  for (uint32_t i = 0; i < numPages; i++) {
    uint32_t offset;
    serialization::readPod(f, offset);
    pageOffsets.push_back(offset);
  }

  f.close();
  totalPages = pageOffsets.size();
  LOG_DBG("TRS", "Loaded page index cache: %d pages", totalPages);
  return true;
}

void TxtReaderActivity::savePageIndexCache() const {
  std::string cachePath = txt->getCachePath() + "/index.bin";
  FsFile f;
  if (!Storage.openFileForWrite("TRS", cachePath, f)) {
    LOG_ERR("TRS", "Failed to save page index cache");
    return;
  }

  // Write header using serialization module
  serialization::writePod(f, CACHE_MAGIC);
  serialization::writePod(f, CACHE_VERSION);
  serialization::writePod(f, static_cast<uint32_t>(txt->getFileSize()));
  serialization::writePod(f, static_cast<int32_t>(viewportWidth));
  serialization::writePod(f, static_cast<int32_t>(linesPerPage));
  serialization::writePod(f, static_cast<int32_t>(cachedFontId));
  serialization::writePod(f, static_cast<int32_t>(cachedScreenMargin));
  serialization::writePod(f, cachedParagraphAlignment);
  serialization::writePod(f, static_cast<uint32_t>(pageOffsets.size()));

  // Write page offsets
  for (size_t offset : pageOffsets) {
    serialization::writePod(f, static_cast<uint32_t>(offset));
  }

  f.close();
  LOG_DBG("TRS", "Saved page index cache: %d pages", totalPages);
}

#ifdef BENCHMARK_MODE
bool TxtReaderActivity::benchRender() {
  if (!txt) {
    return false;
  }

  RenderLock lock(*this);
  render(std::move(lock));
  return true;
}

bool TxtReaderActivity::benchTurnPage(const bool isForwardTurn) {
  if (!txt) {
    return false;
  }
  if (!initialized && !benchRender()) {
    return false;
  }

  if (isForwardTurn) {
    if (currentPage < totalPages - 1) {
      currentPage++;
    }
  } else if (currentPage > 0) {
    currentPage--;
  }

  return benchRender();
}

bool TxtReaderActivity::benchApplyOrientation(const uint8_t orientation) {
  SETTINGS.orientation = orientation;
  if (readerBookState.profile.enabled) {
    readerBookState.profile.settings.orientation = orientation;
    persistReaderState();
  }
  ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
  initialized = false;
  return benchRender();
}
#endif
