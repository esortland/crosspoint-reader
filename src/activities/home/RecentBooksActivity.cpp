#include "RecentBooksActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "FsHelpers.h"
#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr unsigned long GO_HOME_MS = 1000;
}  // namespace

void RecentBooksActivity::loadRecentBooks() {
  recentBooks.clear();
  LIBRARY_INDEX.loadFromFile();
  const auto& books = LIBRARY_INDEX.getBooks();
  recentBooks.reserve(books.size());

  for (const auto& book : books) {
    if (!Storage.exists(book.path.c_str())) {
      continue;
    }
    recentBooks.push_back(book);
  }

  std::sort(recentBooks.begin(), recentBooks.end(), sortByDisplayMetadata);
}

bool RecentBooksActivity::sortByDisplayMetadata(const RecentBook& lhs, const RecentBook& rhs) {
  const std::string leftTitle = lhs.title.empty() ? lhs.path : lhs.title;
  const std::string rightTitle = rhs.title.empty() ? rhs.path : rhs.title;
  if (leftTitle != rightTitle) {
    return leftTitle < rightTitle;
  }
  return lhs.author < rhs.author;
}

bool RecentBooksActivity::shouldIndexPath(const std::string& path) {
  return FsHelpers::hasEpubExtension(path) || FsHelpers::hasXtcExtension(path) || FsHelpers::hasTxtExtension(path) ||
         FsHelpers::hasMarkdownExtension(path);
}

bool RecentBooksActivity::shouldDescendIntoDirectory(const std::string& path) {
  const size_t lastSlash = path.find_last_of('/');
  const std::string leaf = (lastSlash == std::string::npos) ? path : path.substr(lastSlash + 1);
  if (leaf.empty() || leaf[0] == '.') {
    return false;
  }
  return path != "/.crosspoint";
}

void RecentBooksActivity::beginLibraryScan() {
  scanStack.clear();
  scannedBooks.clear();
  scannedBooks.reserve(std::max<size_t>(32, recentBooks.size()));
  scannedEntryCount = 0;
  scanInProgress = false;

  FsFile root = Storage.open("/");
  if (!root || !root.isDirectory()) {
    LOG_ERR("RBA", "Failed to open library root for scan");
    return;
  }

  scanStack.push_back({std::move(root), "/"});
  scanInProgress = true;
}

void RecentBooksActivity::finishLibraryScan() {
  scanInProgress = false;
  scanStack.clear();

  std::sort(scannedBooks.begin(), scannedBooks.end(), sortByDisplayMetadata);
  LIBRARY_INDEX.replaceBooks(std::move(scannedBooks));
  LIBRARY_INDEX.saveToFile();

  recentBooks.clear();
  const auto& indexedBooks = LIBRARY_INDEX.getBooks();
  recentBooks.reserve(indexedBooks.size());
  std::copy_if(indexedBooks.begin(), indexedBooks.end(), std::back_inserter(recentBooks),
               [](const RecentBook& book) { return Storage.exists(book.path.c_str()); });

  if (!recentBooks.empty()) {
    selectorIndex = std::min(selectorIndex, recentBooks.size() - 1);
  } else {
    selectorIndex = 0;
  }
  requestUpdate();
}

void RecentBooksActivity::stepLibraryScan(const size_t budget) {
  if (!scanInProgress) {
    return;
  }

  size_t processed = 0;
  while (processed < budget && !scanStack.empty()) {
    auto& frame = scanStack.back();
    FsFile entry = frame.dir.openNextFile();
    if (!entry) {
      frame.dir.close();
      scanStack.pop_back();
      continue;
    }

    char name[256] = {};
    if (entry.getName(name, sizeof(name)) == 0) {
      entry.close();
      processed++;
      continue;
    }

    const std::string entryName(name);
    const std::string fullPath = (frame.path == "/") ? ("/" + entryName) : (frame.path + "/" + entryName);

    if (entry.isDirectory()) {
      if (shouldDescendIntoDirectory(fullPath)) {
        scanStack.push_back({std::move(entry), fullPath});
      } else {
        entry.close();
      }
      processed++;
      continue;
    }

    if (shouldIndexPath(fullPath)) {
      scannedBooks.push_back(RECENT_BOOKS.getDataFromBook(fullPath));
    }
    entry.close();
    scannedEntryCount++;
    processed++;
  }

  if (scanStack.empty()) {
    finishLibraryScan();
  } else if (processed > 0) {
    requestUpdate();
  }
}

void RecentBooksActivity::onEnter() {
  Activity::onEnter();

  // Load data
  loadRecentBooks();
  beginLibraryScan();

  selectorIndex = 0;
  requestUpdate();
}

void RecentBooksActivity::onExit() {
  Activity::onExit();
  recentBooks.clear();
  scannedBooks.clear();
  scanStack.clear();
  scanInProgress = false;
}

void RecentBooksActivity::loop() {
  const int pageItems = UITheme::getInstance().getNumberOfItemsPerPage(renderer, true, false, true, true);

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (!recentBooks.empty() && selectorIndex < static_cast<int>(recentBooks.size())) {
      LOG_DBG("RBA", "Selected recent book: %s", recentBooks[selectorIndex].path.c_str());
      onSelectBook(recentBooks[selectorIndex].path);
      return;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    onGoHome();
  }

  int listSize = static_cast<int>(recentBooks.size());

  buttonNavigator.onNextRelease([this, listSize] {
    selectorIndex = ButtonNavigator::nextIndex(static_cast<int>(selectorIndex), listSize);
    requestUpdate();
  });

  buttonNavigator.onPreviousRelease([this, listSize] {
    selectorIndex = ButtonNavigator::previousIndex(static_cast<int>(selectorIndex), listSize);
    requestUpdate();
  });

  buttonNavigator.onNextContinuous([this, listSize, pageItems] {
    selectorIndex = ButtonNavigator::nextPageIndex(static_cast<int>(selectorIndex), listSize, pageItems);
    requestUpdate();
  });

  buttonNavigator.onPreviousContinuous([this, listSize, pageItems] {
    selectorIndex = ButtonNavigator::previousPageIndex(static_cast<int>(selectorIndex), listSize, pageItems);
    requestUpdate();
  });

  stepLibraryScan();
}

void RecentBooksActivity::render(RenderLock&&) {
  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  const auto& metrics = UITheme::getInstance().getMetrics();

  std::string subtitle;
  if (scanInProgress) {
    subtitle = std::string(tr(STR_SCANNING)) + " " + std::to_string(scannedEntryCount);
  }
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_LIBRARY),
                 subtitle.empty() ? nullptr : subtitle.c_str());

  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = pageHeight - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
  if (recentBooks.empty()) {
    renderer.drawText(UI_10_FONT_ID, metrics.contentSidePadding, contentTop + 20, tr(STR_NO_FILES_FOUND));
  } else {
    GUI.drawList(
        renderer, Rect{0, contentTop, pageWidth, contentHeight}, recentBooks.size(), selectorIndex,
        [this](int index) { return recentBooks[index].title; }, [this](int index) { return recentBooks[index].author; },
        [this](int index) { return UITheme::getFileIcon(recentBooks[index].path); });
  }

  // Help text
  const auto labels = mappedInput.mapLabels(tr(STR_HOME), tr(STR_OPEN), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer();
}
