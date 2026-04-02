#pragma once

#include <string>
#include <vector>

#include "../Activity.h"

class ReaderStatsActivity final : public Activity {
  std::string title;
  std::vector<std::string> lines;

 public:
  explicit ReaderStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string title,
                               std::vector<std::string> lines)
      : Activity("ReaderStats", renderer, mappedInput), title(std::move(title)), lines(std::move(lines)) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
};
