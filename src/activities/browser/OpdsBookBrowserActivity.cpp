#include "OpdsBookBrowserActivity.h"

#include <Epub.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <OpdsStream.h>
#include <WiFi.h>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/HttpDownloader.h"
#include "util/StringUtils.h"
#include "util/UrlUtils.h"

namespace {
constexpr int PAGE_ITEMS = 23;
}  // namespace

void OpdsBookBrowserActivity::onEnter() {
  Activity::onEnter();

  workerMutex = xSemaphoreCreateMutex();

  state = BrowserState::CHECK_WIFI;
  entries.clear();
  navigationHistory.clear();
  currentPath = "";  // Root path - user provides full URL in settings
  selectorIndex = 0;
  errorMessage.clear();
  statusMessage = tr(STR_CHECKING_WIFI);
  requestUpdate();

  // Check WiFi and connect if needed, then fetch feed
  checkAndConnectWifi();
}

void OpdsBookBrowserActivity::onExit() {
  cancelWorker();
  if (workerTaskHandle) {
    vTaskDelete(workerTaskHandle);
    workerTaskHandle = nullptr;
  }
  if (workerMutex) {
    vSemaphoreDelete(workerMutex);
    workerMutex = nullptr;
  }
  Activity::onExit();

  // Turn off WiFi when exiting
  WiFi.mode(WIFI_OFF);

  entries.clear();
  navigationHistory.clear();
}

void OpdsBookBrowserActivity::loop() {
  consumeWorkerResult();

  // Handle WiFi selection subactivity
  if (state == BrowserState::WIFI_SELECTION) {
    // Should already handled by the WifiSelectionActivity
    return;
  }

  // Handle error state - Confirm retries, Back goes back or home
  if (state == BrowserState::ERROR) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      // Check if WiFi is still connected
      if (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
        // WiFi connected - just retry fetching the feed
        LOG_DBG("OPDS", "Retry: WiFi connected, retrying fetch");
        state = BrowserState::LOADING;
        statusMessage = tr(STR_LOADING);
        requestUpdate();
        beginFetch(currentPath);
      } else {
        // WiFi not connected - launch WiFi selection
        LOG_DBG("OPDS", "Retry: WiFi not connected, launching selection");
        launchWifiSelection();
      }
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      navigateBack();
    }
    return;
  }

  // Handle WiFi check state - only Back works
  if (state == BrowserState::CHECK_WIFI) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      onGoHome();
    }
    return;
  }

  // Handle loading state - only Back works
  if (state == BrowserState::LOADING) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      if (workerTaskHandle) {
        pendingNavigateBack = true;
        cancelWorker();
      } else {
        navigateBack();
      }
    }
    return;
  }

  // Handle downloading state - Back cancels
  if (state == BrowserState::DOWNLOADING) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      cancelWorker();
    }
    return;
  }

  // Handle browsing state
  if (state == BrowserState::BROWSING) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      if (!entries.empty()) {
        const auto& entry = entries[selectorIndex];
        if (entry.type == OpdsEntryType::BOOK) {
          beginDownload(entry);
        } else {
          navigateToEntry(entry);
        }
      }
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      navigateBack();
    }

    // Handle navigation
    if (!entries.empty()) {
      buttonNavigator.onNextRelease([this] {
        selectorIndex = ButtonNavigator::nextIndex(selectorIndex, entries.size());
        requestUpdate();
      });

      buttonNavigator.onPreviousRelease([this] {
        selectorIndex = ButtonNavigator::previousIndex(selectorIndex, entries.size());
        requestUpdate();
      });

      buttonNavigator.onNextContinuous([this] {
        selectorIndex = ButtonNavigator::nextPageIndex(selectorIndex, entries.size(), PAGE_ITEMS);
        requestUpdate();
      });

      buttonNavigator.onPreviousContinuous([this] {
        selectorIndex = ButtonNavigator::previousPageIndex(selectorIndex, entries.size(), PAGE_ITEMS);
        requestUpdate();
      });
    }
  }
}

void OpdsBookBrowserActivity::render(RenderLock&&) {
  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  renderer.drawCenteredText(UI_12_FONT_ID, 15, tr(STR_OPDS_BROWSER), true, EpdFontFamily::BOLD);

  if (state == BrowserState::CHECK_WIFI) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, statusMessage.c_str());
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  if (state == BrowserState::LOADING) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, statusMessage.c_str());
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  if (state == BrowserState::ERROR) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 20, tr(STR_ERROR_MSG));
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 + 10, errorMessage.c_str());
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_RETRY), "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  if (state == BrowserState::DOWNLOADING) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 40, tr(STR_DOWNLOADING));
    const auto maxWidth = pageWidth - 40;
    // Trim long titles to keep them within the screen bounds.
    auto title = renderer.truncatedText(UI_10_FONT_ID, statusMessage.c_str(), maxWidth);
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 10, title.c_str());
    if (downloadTotal > 0) {
      const int barWidth = pageWidth - 100;
      constexpr int barHeight = 20;
      constexpr int barX = 50;
      const int barY = pageHeight / 2 + 20;
      GUI.drawProgressBar(renderer, Rect{barX, barY, barWidth, barHeight}, downloadProgress, downloadTotal);
    }
    const auto labels = mappedInput.mapLabels(tr(STR_CANCEL), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  // Browsing state
  // Show appropriate button hint based on selected entry type
  const char* confirmLabel = tr(STR_OPEN);
  if (!entries.empty() && entries[selectorIndex].type == OpdsEntryType::BOOK) {
    confirmLabel = tr(STR_DOWNLOAD);
  }
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), confirmLabel, tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  if (entries.empty()) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, tr(STR_NO_ENTRIES));
    renderer.displayBuffer();
    return;
  }

  const auto pageStartIndex = selectorIndex / PAGE_ITEMS * PAGE_ITEMS;
  renderer.fillRect(0, 60 + (selectorIndex % PAGE_ITEMS) * 30 - 2, pageWidth - 1, 30);

  for (size_t i = pageStartIndex; i < entries.size() && i < static_cast<size_t>(pageStartIndex + PAGE_ITEMS); i++) {
    const auto& entry = entries[i];

    // Format display text with type indicator
    std::string displayText;
    if (entry.type == OpdsEntryType::NAVIGATION) {
      displayText = "> " + entry.title;  // Folder/navigation indicator
    } else {
      // Book: "Title - Author" or just "Title"
      displayText = entry.title;
      if (!entry.author.empty()) {
        displayText += " - " + entry.author;
      }
    }

    auto item = renderer.truncatedText(UI_10_FONT_ID, displayText.c_str(), renderer.getScreenWidth() - 40);
    renderer.drawText(UI_10_FONT_ID, 20, 60 + (i % PAGE_ITEMS) * 30, item.c_str(),
                      i != static_cast<size_t>(selectorIndex));
  }

  renderer.displayBuffer();
}

void OpdsBookBrowserActivity::beginFetch(const std::string& path) {
  const char* serverUrl = SETTINGS.opdsServerUrl;
  if (strlen(serverUrl) == 0) {
    state = BrowserState::ERROR;
    errorMessage = tr(STR_NO_SERVER_URL);
    requestUpdate();
    return;
  }

  std::string url = UrlUtils::buildUrl(serverUrl, path);
  entries.clear();
  selectorIndex = 0;
  state = BrowserState::LOADING;
  statusMessage = tr(STR_LOADING);
  launchWorker(WorkerMode::FETCH, url);
}

void OpdsBookBrowserActivity::navigateToEntry(const OpdsEntry& entry) {
  // Push current path to history before navigating
  navigationHistory.push_back(currentPath);
  currentPath = entry.href;

  state = BrowserState::LOADING;
  statusMessage = tr(STR_LOADING);
  entries.clear();
  selectorIndex = 0;
  requestUpdate(true);  // Force update to show loading state immediately before fetch

  beginFetch(currentPath);
}

void OpdsBookBrowserActivity::navigateBack() {
  if (navigationHistory.empty()) {
    // At root, go home
    onGoHome();
  } else {
    // Go back to previous catalog
    currentPath = navigationHistory.back();
    navigationHistory.pop_back();
    beginFetch(currentPath);
  }
}

void OpdsBookBrowserActivity::beginDownload(const OpdsEntry& book) {
  state = BrowserState::DOWNLOADING;
  statusMessage = book.title;
  downloadProgress = 0;
  downloadTotal = 0;
  requestUpdate(true);

  // Build full download URL
  std::string downloadUrl = UrlUtils::buildUrl(SETTINGS.opdsServerUrl, book.href);
  const std::string filename = buildDownloadPath(book);

  LOG_DBG("OPDS", "Downloading: %s -> %s", downloadUrl.c_str(), filename.c_str());
  launchWorker(WorkerMode::DOWNLOAD, downloadUrl, filename);
}

std::string OpdsBookBrowserActivity::buildDownloadPath(const OpdsEntry& book) const {
  std::string baseName = book.title;
  if (!book.author.empty()) {
    baseName += " - " + book.author;
  }

  const std::string sanitized = StringUtils::sanitizeFilename(baseName);
  const std::string preferredPath = "/" + (sanitized.empty() ? std::string("downloaded-book") : sanitized) + ".epub";
  return makeUniquePath(preferredPath);
}

std::string OpdsBookBrowserActivity::makeUniquePath(const std::string& preferredPath) const {
  if (!Storage.exists(preferredPath.c_str())) {
    return preferredPath;
  }

  const size_t dotPos = preferredPath.find_last_of('.');
  const std::string base = dotPos == std::string::npos ? preferredPath : preferredPath.substr(0, dotPos);
  const std::string ext = dotPos == std::string::npos ? "" : preferredPath.substr(dotPos);
  for (int suffix = 2; suffix < 1000; ++suffix) {
    const std::string candidate = base + " (" + std::to_string(suffix) + ")" + ext;
    if (!Storage.exists(candidate.c_str())) {
      return candidate;
    }
  }

  return base + "-" + std::to_string(millis()) + ext;
}

void OpdsBookBrowserActivity::checkAndConnectWifi() {
  // Already connected? Verify connection is valid by checking IP
  if (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
    state = BrowserState::LOADING;
    statusMessage = tr(STR_LOADING);
    requestUpdate();
    beginFetch(currentPath);
    return;
  }

  // Not connected - launch WiFi selection screen directly
  launchWifiSelection();
}

void OpdsBookBrowserActivity::launchWifiSelection() {
  state = BrowserState::WIFI_SELECTION;
  requestUpdate();

  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) { onWifiSelectionComplete(!result.isCancelled); });
}

void OpdsBookBrowserActivity::onWifiSelectionComplete(const bool connected) {
  if (connected) {
    LOG_DBG("OPDS", "WiFi connected via selection, fetching feed");
    state = BrowserState::LOADING;
    statusMessage = tr(STR_LOADING);
    requestUpdate(true);  // Force update to show loading state immediately before fetch
    beginFetch(currentPath);
  } else {
    LOG_DBG("OPDS", "WiFi selection cancelled/failed");
    // Force disconnect to ensure clean state for next retry
    // This prevents stale connection status from interfering
    WiFi.disconnect();
    WiFi.mode(WIFI_OFF);
    state = BrowserState::ERROR;
    errorMessage = tr(STR_WIFI_CONN_FAILED);
    requestUpdate();
  }
}

void OpdsBookBrowserActivity::launchWorker(const WorkerMode mode, const std::string& url, const std::string& destPath) {
  if (workerTaskHandle) {
    cancelWorker();
  }

  workerMode = mode;
  workerUrl = url;
  workerDestPath = destPath;
  cancelRequested = false;
  pendingNavigateBack = false;
  pendingEntries.clear();
  pendingCompletedPath.clear();
  pendingErrorMessage.clear();
  pendingResultReady = false;

  if (xTaskCreate(&workerTaskTrampoline, mode == WorkerMode::FETCH ? "OpdsFetch" : "OpdsDownload",
                  4096,  // Network/HTTP worker task stack
                  this, 1, &workerTaskHandle) != pdPASS) {
    workerTaskHandle = nullptr;
    state = BrowserState::ERROR;
    errorMessage = (mode == WorkerMode::FETCH) ? tr(STR_FETCH_FEED_FAILED) : tr(STR_DOWNLOAD_FAILED);
    requestUpdate();
  }
}

void OpdsBookBrowserActivity::cancelWorker() { cancelRequested = true; }

void OpdsBookBrowserActivity::consumeWorkerResult() {
  if (!pendingResultReady || !workerMutex) {
    return;
  }

  xSemaphoreTake(workerMutex, portMAX_DELAY);
  const BrowserState nextState = pendingState;
  std::vector<OpdsEntry> nextEntries = std::move(pendingEntries);
  std::string completedPath = std::move(pendingCompletedPath);
  std::string nextError = std::move(pendingErrorMessage);
  pendingEntries.clear();
  pendingCompletedPath.clear();
  pendingErrorMessage.clear();
  pendingResultReady = false;
  xSemaphoreGive(workerMutex);

  if (nextState == BrowserState::BROWSING) {
    if (!completedPath.empty()) {
      pendingCompletedPath = std::move(completedPath);
      handleDownloadComplete();
      return;
    }

    if (workerMode == WorkerMode::DOWNLOAD) {
      state = BrowserState::BROWSING;
      requestUpdate();
      return;
    }

    if (pendingNavigateBack) {
      pendingNavigateBack = false;
      navigateBack();
      return;
    }

    entries = std::move(nextEntries);
    selectorIndex = 0;
    state = BrowserState::BROWSING;
    requestUpdate();
    return;
  }

  state = BrowserState::ERROR;
  errorMessage = std::move(nextError);
  requestUpdate();
}

void OpdsBookBrowserActivity::handleDownloadComplete() {
  const std::string filename = std::move(pendingCompletedPath);
  pendingCompletedPath.clear();
  if (filename.empty()) {
    return;
  }

  LOG_DBG("OPDS", "Download complete: %s", filename.c_str());
  Epub epub(filename, "/.crosspoint");
  epub.clearCache();
  LOG_DBG("OPDS", "Cleared cache for: %s", filename.c_str());
  activityManager.goToReader(filename);
}

void OpdsBookBrowserActivity::workerTaskTrampoline(void* ctx) {
  auto* activity = static_cast<OpdsBookBrowserActivity*>(ctx);

  const std::string url = activity->workerUrl;
  const std::string destPath = activity->workerDestPath;
  const WorkerMode mode = activity->workerMode;
  HttpDownloader::AbortCallback abortCallback{
      activity, [](void* abortCtx) { return static_cast<OpdsBookBrowserActivity*>(abortCtx)->cancelRequested; }};

  BrowserState nextState = BrowserState::ERROR;
  std::vector<OpdsEntry> fetchedEntries;
  std::string completedPath;
  std::string nextError = tr(STR_DOWNLOAD_FAILED);

  if (mode == WorkerMode::FETCH) {
    OpdsParser parser;
    OpdsParserStream stream{parser};
    const auto result = HttpDownloader::fetchUrlToStream(url, stream, abortCallback);
    if (result == HttpDownloader::OK) {
      if (parser) {
        fetchedEntries = std::move(parser).getEntries();
        if (!fetchedEntries.empty()) {
          nextState = BrowserState::BROWSING;
        } else {
          nextError = tr(STR_NO_ENTRIES);
        }
      } else {
        nextError = tr(STR_PARSE_FEED_FAILED);
      }
    } else if (result == HttpDownloader::ABORTED) {
      nextState = BrowserState::BROWSING;
    } else {
      nextError = tr(STR_FETCH_FEED_FAILED);
    }
  } else {
    HttpDownloader::ProgressCallback progressCallback(
        activity, [](void* progressCtx, const size_t downloaded, const size_t total) {
          auto* opds = static_cast<OpdsBookBrowserActivity*>(progressCtx);
          opds->downloadProgress = downloaded;
          opds->downloadTotal = total;
          opds->requestUpdate(true);
        });
    const auto result = HttpDownloader::downloadToFile(url, destPath, progressCallback, abortCallback);
    if (result == HttpDownloader::OK) {
      nextState = BrowserState::BROWSING;
      completedPath = destPath;
    } else if (result == HttpDownloader::ABORTED) {
      nextState = BrowserState::BROWSING;
    } else {
      nextError = tr(STR_DOWNLOAD_FAILED);
    }
  }

  if (activity->workerMutex) {
    xSemaphoreTake(activity->workerMutex, portMAX_DELAY);
    activity->pendingState = nextState;
    activity->pendingEntries = std::move(fetchedEntries);
    activity->pendingCompletedPath = std::move(completedPath);
    activity->pendingErrorMessage = std::move(nextError);
    activity->pendingResultReady = true;
    xSemaphoreGive(activity->workerMutex);
  }

  activity->workerTaskHandle = nullptr;
  activity->requestUpdate(true);
  vTaskDelete(nullptr);
}
