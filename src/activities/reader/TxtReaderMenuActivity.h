#pragma once

#include <I18n.h>

#include <string>
#include <vector>

#include "../Activity.h"
#include "util/ButtonNavigator.h"

class TxtReaderMenuActivity final : public Activity {
 public:
  enum class MenuAction {
    ROTATE_SCREEN,
    ADD_BOOKMARK,
    BOOKMARKS,
    READING_STATS,
    TOGGLE_BOOK_PROFILE,
    GO_HOME,
  };

  explicit TxtReaderMenuActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string title,
                                 int currentPage, int totalPages, int bookProgressPercent, uint8_t currentOrientation,
                                 bool bookProfileEnabled);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  struct MenuItem {
    MenuAction action;
    StrId labelId;
  };

  static std::vector<MenuItem> buildMenuItems();

  const std::vector<MenuItem> menuItems;
  ButtonNavigator buttonNavigator;
  std::string title;
  int currentPage = 0;
  int totalPages = 0;
  int bookProgressPercent = 0;
  uint8_t pendingOrientation = 0;
  bool bookProfileEnabled = false;
  int selectedIndex = 0;
  const std::vector<StrId> orientationLabels = {StrId::STR_PORTRAIT, StrId::STR_LANDSCAPE_CW, StrId::STR_INVERTED,
                                                StrId::STR_LANDSCAPE_CCW};
};
