#pragma once
#include <Epub.h>
#include <Epub/FootnoteEntry.h>
#include <Epub/Section.h>

#include "EpubReaderMenuActivity.h"
#include "ReaderBookState.h"
#include "ReaderProgressDebouncer.h"
#include "activities/Activity.h"

class EpubReaderActivity final : public Activity {
  std::shared_ptr<Epub> epub;
  std::unique_ptr<Section> section = nullptr;
  int currentSpineIndex = 0;
  int nextPageNumber = 0;
  // Set when navigating to a footnote href with a fragment (e.g. #note1).
  // Cleared on the next render after the new section loads and resolves it to a page.
  std::string pendingAnchor;
  int pagesUntilFullRefresh = 0;
  int cachedSpineIndex = 0;
  int cachedChapterTotalPageCount = 0;
  unsigned long lastPageTurnTime = 0UL;
  unsigned long pageTurnDuration = 0UL;
  // Signals that the next render should reposition within the newly loaded section
  // based on a cross-book percentage jump.
  bool pendingPercentJump = false;
  // Normalized 0.0-1.0 progress within the target spine item, computed from book percentage.
  float pendingSpineProgress = 0.0f;
  bool pendingScreenshot = false;
  bool skipNextButtonCheck = false;  // Skip button processing for one frame after subactivity exit
  bool automaticPageTurnActive = false;

  // Footnote support
  std::vector<FootnoteEntry> currentPageFootnotes;
  struct SavedPosition {
    int spineIndex;
    int pageNumber;
  };
  static constexpr int MAX_FOOTNOTE_DEPTH = 3;
  SavedPosition savedPositions[MAX_FOOTNOTE_DEPTH] = {};
  int footnoteDepth = 0;
  ReaderProgressDebouncer progressDebouncer;
  ReaderBookState readerBookState;
  ReaderSettingsSnapshot globalSettingsSnapshot = {};
  bool hasGlobalSettingsSnapshot = false;
  unsigned long lastManualPageTurnAt = 0UL;
  float averageManualPageTurnMs = 0.0f;
  uint16_t manualPageTurnSamples = 0;

  void renderContents(std::unique_ptr<Page> page, int orientedMarginTop, int orientedMarginRight,
                      int orientedMarginBottom, int orientedMarginLeft);
  void renderStatusBar() const;
  void silentIndexNextChapterIfNeeded(uint16_t viewportWidth, uint16_t viewportHeight);
  bool saveProgress(int spineIndex, int currentPage, int pageCount);
  bool persistProgressIfNeeded(const ReaderProgressSnapshot& snapshot, bool force = false);
  ReaderProgressSnapshot currentProgressSnapshot() const;
  // Jump to a percentage of the book (0-100), mapping it to spine and page.
  void jumpToPercent(int percent);
  void onReaderMenuConfirm(EpubReaderMenuActivity::MenuAction action);
  void applyOrientation(uint8_t orientation);
  void toggleAutoPageTurn(uint8_t selectedPageTurnOption);
  void pageTurn(bool isForwardTurn);
  void recordManualPageTurn();
  bool persistReaderState() const;
  void applyBookProfileIfNeeded();
  void restoreGlobalSettingsSnapshot();
  void openBookProfileSettings();
  void applyBookProfileSettings(const BookProfileSettingsResult& result);
  void captureBookmark();
  void openBookmarks();
  void showReadingStats();
  std::string getCurrentChapterTitle() const;
  std::string buildBookmarkLabel() const;
  bool getViewportSize(uint16_t& viewportWidth, uint16_t& viewportHeight) const;
  bool estimateBookPages(int& currentBookPage, int& totalBookPages);

  // Footnote navigation
  void navigateToHref(const std::string& href, bool savePosition = false);
  void restoreSavedPosition();

 public:
  explicit EpubReaderActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::unique_ptr<Epub> epub)
      : Activity("EpubReader", renderer, mappedInput), epub(std::move(epub)) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&& lock) override;
  bool isReaderActivity() const override { return true; }

#ifdef BENCHMARK_MODE
  bool benchRender();
  bool benchTurnPage(bool isForwardTurn);
  bool benchJumpToChapter(int targetSpineIndex, bool goToLastPage = false);
  bool benchJumpToPercent(int percent);
  bool benchApplyOrientation(uint8_t orientation);
  int benchGetCurrentPageNumber() const;
  int benchGetCurrentChapterPageCount() const;
  int benchGetCurrentSpineIndex() const { return currentSpineIndex; }
  int benchGetSpineCount() const { return epub ? epub->getSpineItemsCount() : 0; }
#endif
};
