#pragma once

#include <string>
#include <vector>

#include "../Activity.h"
#include "util/ButtonNavigator.h"

struct ReaderBookmarkListItem {
  std::string title;
  std::string subtitle;
  int chapterIndex = 0;
  int page = 0;
};

class ReaderBookmarkSelectionActivity final : public Activity {
  ButtonNavigator buttonNavigator;
  std::string title;
  std::vector<ReaderBookmarkListItem> bookmarks;
  int selectorIndex = 0;

 public:
  explicit ReaderBookmarkSelectionActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string title,
                                           std::vector<ReaderBookmarkListItem> bookmarks)
      : Activity("ReaderBookmarkSelection", renderer, mappedInput),
        title(std::move(title)),
        bookmarks(std::move(bookmarks)) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
};
