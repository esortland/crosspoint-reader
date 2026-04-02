#pragma once
#include <OpdsParser.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <string>
#include <vector>

#include "../Activity.h"
#include "util/ButtonNavigator.h"

/**
 * Activity for browsing and downloading books from an OPDS server.
 * Supports navigation through catalog hierarchy and downloading EPUBs.
 * When WiFi connection fails, launches WiFi selection to let user connect.
 */
class OpdsBookBrowserActivity final : public Activity {
 public:
  enum class BrowserState {
    CHECK_WIFI,      // Checking WiFi connection
    WIFI_SELECTION,  // WiFi selection subactivity is active
    LOADING,         // Fetching OPDS feed
    BROWSING,        // Displaying entries (navigation or books)
    DOWNLOADING,     // Downloading selected EPUB
    ERROR            // Error state with message
  };

  explicit OpdsBookBrowserActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("OpdsBookBrowser", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  ButtonNavigator buttonNavigator;
  BrowserState state = BrowserState::LOADING;
  std::vector<OpdsEntry> entries;
  std::vector<std::string> navigationHistory;  // Stack of previous feed paths for back navigation
  std::string currentPath;                     // Current feed path being displayed
  int selectorIndex = 0;
  std::string errorMessage;
  std::string statusMessage;
  size_t downloadProgress = 0;
  size_t downloadTotal = 0;
  TaskHandle_t workerTaskHandle = nullptr;
  SemaphoreHandle_t workerMutex = nullptr;
  bool cancelRequested = false;
  bool pendingNavigateBack = false;
  std::vector<OpdsEntry> pendingEntries;
  std::string pendingCompletedPath;
  std::string pendingErrorMessage;
  BrowserState pendingState = BrowserState::CHECK_WIFI;
  bool pendingResultReady = false;

  enum class WorkerMode { FETCH, DOWNLOAD };
  WorkerMode workerMode = WorkerMode::FETCH;
  std::string workerUrl;
  std::string workerDestPath;

  void checkAndConnectWifi();
  void launchWifiSelection();
  void onWifiSelectionComplete(bool connected);
  void beginFetch(const std::string& path);
  void navigateToEntry(const OpdsEntry& entry);
  void navigateBack();
  void beginDownload(const OpdsEntry& book);
  std::string buildDownloadPath(const OpdsEntry& book) const;
  std::string makeUniquePath(const std::string& preferredPath) const;
  void launchWorker(WorkerMode mode, const std::string& url, const std::string& destPath = "");
  void cancelWorker();
  void consumeWorkerResult();
  void handleDownloadComplete();
  static void workerTaskTrampoline(void* ctx);
  bool preventAutoSleep() override { return true; }
};
