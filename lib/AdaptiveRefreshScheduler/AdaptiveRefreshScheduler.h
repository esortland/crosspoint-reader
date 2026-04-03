#pragma once

#include <HalDisplay.h>

#include <array>
#include <cstddef>
#include <cstdint>

class AdaptiveRefreshScheduler {
 public:
  enum class SceneType : uint8_t {
    Generic = 0,
    ReaderText,
    ReaderImage,
    UI,
  };

  struct Decision {
    HalDisplay::RefreshMode mode = HalDisplay::FAST_REFRESH;
    const char* reason = "adaptive_unknown";
    uint8_t dirtyTilePercent = 0;
    uint8_t densityDeltaPercent = 0;
    uint16_t ghostScore = 0;
    uint8_t partialsSinceStrongRefresh = 0;
  };

  static AdaptiveRefreshScheduler& getInstance();

  void setScene(SceneType sceneType);
  void setStrongRefreshInterval(uint8_t interval);
  void invalidate();

  Decision planAutoRefresh(const uint8_t* framebuffer, size_t size);
  Decision noteExplicitRefresh(const uint8_t* framebuffer, size_t size, HalDisplay::RefreshMode refreshMode);

 private:
  static constexpr int kTileWidth = 16;
  static constexpr int kTileHeight = 16;
  static constexpr int kTilesX = HalDisplay::DISPLAY_WIDTH / kTileWidth;
  static constexpr int kTilesY = HalDisplay::DISPLAY_HEIGHT / kTileHeight;
  static constexpr int kTileCount = kTilesX * kTilesY;

  std::array<uint16_t, kTileCount> previousTileSignatures = {};
  std::array<uint8_t, kTileCount> previousTileDensities = {};
  SceneType currentScene = SceneType::Generic;
  uint16_t ghostScore = 0;
  uint8_t partialsSinceStrongRefresh = 0;
  uint8_t strongRefreshInterval = 10;
  bool hasPreviousFrame = false;

  Decision analyzeFrame(const uint8_t* framebuffer, size_t size, bool autoSelect, HalDisplay::RefreshMode refreshMode);
};
