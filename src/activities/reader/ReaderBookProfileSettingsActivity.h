#pragma once

#include "ReaderBookState.h"
#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

class ReaderBookProfileSettingsActivity final : public Activity {
 public:
  ReaderBookProfileSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, bool enabled,
                                    ReaderSettingsSnapshot settings)
      : Activity("ReaderBookProfileSettings", renderer, mappedInput), enabled(enabled), settings(std::move(settings)) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  ButtonNavigator buttonNavigator;
  int selectedIndex = 0;
  bool enabled = false;
  ReaderSettingsSnapshot settings = {};

  void handleSelection();
  ActivityResult buildResult() const;
};
