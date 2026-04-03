#pragma once

#include <Txt.h>

#include <vector>

#include "CrossPointSettings.h"
#include "ReaderBookState.h"
#include "ReaderProgressDebouncer.h"
#include "activities/Activity.h"

class TxtReaderActivity final : public Activity {
  std::unique_ptr<Txt> txt;

  int currentPage = 0;
  int totalPages = 1;
  int pagesUntilFullRefresh = 0;

  // Streaming text reader - stores file offsets for each page
  std::vector<size_t> pageOffsets;  // File offset for start of each page
  std::vector<std::string> currentPageLines;
  int linesPerPage = 0;
  int viewportWidth = 0;
  bool initialized = false;
  uint8_t* pageReadBuffer = nullptr;
  ReaderProgressDebouncer progressDebouncer;

  // Cached settings for cache validation (different fonts/margins require re-indexing)
  int cachedFontId = 0;
  uint8_t cachedScreenMargin = 0;
  uint8_t cachedParagraphAlignment = CrossPointSettings::LEFT_ALIGN;
  int cachedOrientedMarginTop = 0;
  int cachedOrientedMarginRight = 0;
  int cachedOrientedMarginBottom = 0;
  int cachedOrientedMarginLeft = 0;
  ReaderBookState readerBookState;
  ReaderSettingsSnapshot globalSettingsSnapshot = {};
  bool hasGlobalSettingsSnapshot = false;
  unsigned long lastManualPageTurnAt = 0UL;
  float averageManualPageTurnMs = 0.0f;
  uint16_t manualPageTurnSamples = 0;

  void renderPage();
  void renderStatusBar() const;

  void initializeReader();
  bool loadPageAtOffset(size_t offset, std::vector<std::string>& outLines, size_t& nextOffset);
  void buildPageIndex();
  bool loadPageIndexCache();
  void savePageIndexCache() const;
  bool saveProgress() const;
  bool persistProgressIfNeeded(bool force = false);
  ReaderProgressSnapshot currentProgressSnapshot() const;
  void loadProgress();
  bool persistReaderState() const;
  void applyBookProfileIfNeeded();
  void restoreGlobalSettingsSnapshot();
  void recordManualPageTurn();
  void openBookProfileSettings();
  void applyBookProfileSettings(const BookProfileSettingsResult& result);
  void captureBookmark();
  void openBookmarks();
  void showReadingStats();
  std::string buildBookmarkLabel() const;
  void onReaderMenuConfirm(int action);

 public:
  explicit TxtReaderActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::unique_ptr<Txt> txt)
      : Activity("TxtReader", renderer, mappedInput), txt(std::move(txt)) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool isReaderActivity() const override { return true; }

#ifdef BENCHMARK_MODE
  bool benchRender();
  bool benchTurnPage(bool isForwardTurn);
  bool benchApplyOrientation(uint8_t orientation);
  int benchGetCurrentPage() const { return currentPage; }
  int benchGetTotalPages() const { return totalPages; }
#endif
};
