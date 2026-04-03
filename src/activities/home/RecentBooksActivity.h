#pragma once
#include <HalStorage.h>
#include <I18n.h>

#include <functional>
#include <string>
#include <vector>

#include "../Activity.h"
#include "LibraryIndexStore.h"
#include "RecentBooksStore.h"
#include "util/ButtonNavigator.h"

class RecentBooksActivity final : public Activity {
 private:
  struct ScanFrame {
    FsFile dir;
    std::string path;
  };

  ButtonNavigator buttonNavigator;

  size_t selectorIndex = 0;

  std::vector<RecentBook> recentBooks;
  std::vector<RecentBook> scannedBooks;
  std::vector<ScanFrame> scanStack;
  bool scanInProgress = false;
  size_t scannedEntryCount = 0;
  bool hasRenderedFrame = false;
  size_t lastRenderedSelectorIndex = 0;
  size_t lastRenderedPageStartIndex = 0;
  size_t lastRenderedBookCount = 0;
  std::string lastRenderedSubtitle;

  void loadRecentBooks();
  void beginLibraryScan();
  void stepLibraryScan(size_t budget = 12);
  void finishLibraryScan();
  static bool shouldIndexPath(const std::string& path);
  static bool shouldDescendIntoDirectory(const std::string& path);
  static bool sortByDisplayMetadata(const RecentBook& lhs, const RecentBook& rhs);

 public:
  explicit RecentBooksActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("RecentBooks", renderer, mappedInput) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
};
