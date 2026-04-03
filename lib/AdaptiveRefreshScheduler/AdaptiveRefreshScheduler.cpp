#include "AdaptiveRefreshScheduler.h"

#include <algorithm>
#include <cstdlib>

namespace {

constexpr int kDisplayWidthBytes = HalDisplay::DISPLAY_WIDTH_BYTES;

uint8_t percentOf(const uint32_t value, const uint32_t total) {
  if (total == 0) {
    return 0;
  }
  return static_cast<uint8_t>(std::min<uint32_t>(100, (value * 100U) / total));
}

uint16_t clampGhostScore(const int score) { return static_cast<uint16_t>(std::clamp(score, 0, 1023)); }

}  // namespace

AdaptiveRefreshScheduler& AdaptiveRefreshScheduler::getInstance() {
  static AdaptiveRefreshScheduler instance;
  return instance;
}

void AdaptiveRefreshScheduler::setScene(const SceneType sceneType) { currentScene = sceneType; }

void AdaptiveRefreshScheduler::setStrongRefreshInterval(const uint8_t interval) {
  strongRefreshInterval = std::max<uint8_t>(1, interval);
}

void AdaptiveRefreshScheduler::invalidate() {
  hasPreviousFrame = false;
  ghostScore = 0;
  partialsSinceStrongRefresh = 0;
  strongRefreshInterval = 10;
  currentScene = SceneType::Generic;
}

AdaptiveRefreshScheduler::Decision AdaptiveRefreshScheduler::planAutoRefresh(const uint8_t* framebuffer,
                                                                             const size_t size) {
  return analyzeFrame(framebuffer, size, true, HalDisplay::FAST_REFRESH);
}

AdaptiveRefreshScheduler::Decision AdaptiveRefreshScheduler::noteExplicitRefresh(const uint8_t* framebuffer,
                                                                                 const size_t size,
                                                                                 const HalDisplay::RefreshMode refreshMode) {
  return analyzeFrame(framebuffer, size, false, refreshMode);
}

AdaptiveRefreshScheduler::Decision AdaptiveRefreshScheduler::analyzeFrame(const uint8_t* framebuffer, const size_t size,
                                                                          const bool autoSelect,
                                                                          const HalDisplay::RefreshMode refreshMode) {
  Decision decision = {};
  decision.mode = refreshMode;

  if (!framebuffer || size != HalDisplay::BUFFER_SIZE) {
    decision.reason = autoSelect ? "adaptive_invalid_frame" : "explicit_invalid_frame";
    return decision;
  }

  uint32_t dirtyTiles = 0;
  uint32_t densityDeltaTotal = 0;

  for (int tileY = 0; tileY < kTilesY; tileY++) {
    for (int tileX = 0; tileX < kTilesX; tileX++) {
      const int tileIndex = tileY * kTilesX + tileX;
      const int startByteX = tileX * (kTileWidth / 8);
      const int startY = tileY * kTileHeight;

      uint16_t signature = 0;
      uint16_t blackPixels = 0;
      for (int row = 0; row < kTileHeight; row++) {
        const size_t rowOffset = static_cast<size_t>(startY + row) * kDisplayWidthBytes + startByteX;
        const uint8_t byteA = framebuffer[rowOffset];
        const uint8_t byteB = framebuffer[rowOffset + 1];

        signature = static_cast<uint16_t>((signature * 257U) ^ static_cast<uint16_t>(byteA + 1U));
        signature = static_cast<uint16_t>((signature * 257U) ^ static_cast<uint16_t>(byteB + 1U));

        blackPixels += static_cast<uint16_t>(8 - __builtin_popcount(static_cast<unsigned int>(byteA)));
        blackPixels += static_cast<uint16_t>(8 - __builtin_popcount(static_cast<unsigned int>(byteB)));
      }

      const uint8_t currentDensity = static_cast<uint8_t>(blackPixels);

      if (hasPreviousFrame && (signature != previousTileSignatures[tileIndex])) {
        dirtyTiles++;
        densityDeltaTotal += static_cast<uint32_t>(
            std::abs(static_cast<int>(currentDensity) - static_cast<int>(previousTileDensities[tileIndex])));
      }

      previousTileSignatures[tileIndex] = signature;
      previousTileDensities[tileIndex] = currentDensity;
    }
  }

  decision.dirtyTilePercent = percentOf(dirtyTiles, kTileCount);
  if (dirtyTiles > 0) {
    decision.densityDeltaPercent = percentOf(densityDeltaTotal, dirtyTiles * kTileWidth * kTileHeight);
  }

  if (autoSelect) {
    if (!hasPreviousFrame) {
      decision.mode = HalDisplay::HALF_REFRESH;
      decision.reason = "adaptive_initial_half";
    } else {
      const uint8_t refreshFrequency = strongRefreshInterval;
      const bool forceStrongRefresh =
          partialsSinceStrongRefresh >= refreshFrequency || ghostScore >= 160 || decision.densityDeltaPercent >= 45;
      const bool forceFullRefresh =
          ghostScore >= 260 && partialsSinceStrongRefresh >= static_cast<uint8_t>(refreshFrequency * 2) &&
          decision.dirtyTilePercent >= 85;

      switch (currentScene) {
        case SceneType::UI:
          if (forceFullRefresh) {
            decision.mode = HalDisplay::FULL_REFRESH;
            decision.reason = "adaptive_ui_full";
          } else if (forceStrongRefresh || decision.dirtyTilePercent >= 92) {
            decision.mode = HalDisplay::HALF_REFRESH;
            decision.reason = "adaptive_ui_half";
          } else {
            decision.mode = HalDisplay::FAST_REFRESH;
            decision.reason = "adaptive_ui_fast";
          }
          break;
        case SceneType::ReaderImage:
          if (forceFullRefresh) {
            decision.mode = HalDisplay::FULL_REFRESH;
            decision.reason = "adaptive_image_full";
          } else if (forceStrongRefresh || decision.dirtyTilePercent >= 72) {
            decision.mode = HalDisplay::HALF_REFRESH;
            decision.reason = "adaptive_image_half";
          } else {
            decision.mode = HalDisplay::FAST_REFRESH;
            decision.reason = "adaptive_image_fast";
          }
          break;
        case SceneType::ReaderText:
          if (forceFullRefresh) {
            decision.mode = HalDisplay::FULL_REFRESH;
            decision.reason = "adaptive_text_full";
          } else if (forceStrongRefresh || decision.dirtyTilePercent >= 90) {
            decision.mode = HalDisplay::HALF_REFRESH;
            decision.reason = "adaptive_text_half";
          } else {
            decision.mode = HalDisplay::FAST_REFRESH;
            decision.reason = "adaptive_text_fast";
          }
          break;
        case SceneType::Generic:
        default:
          if (forceFullRefresh) {
            decision.mode = HalDisplay::FULL_REFRESH;
            decision.reason = "adaptive_generic_full";
          } else if (forceStrongRefresh || decision.dirtyTilePercent >= 85) {
            decision.mode = HalDisplay::HALF_REFRESH;
            decision.reason = "adaptive_generic_half";
          } else {
            decision.mode = HalDisplay::FAST_REFRESH;
            decision.reason = "adaptive_generic_fast";
          }
          break;
      }
    }
  } else {
    switch (refreshMode) {
      case HalDisplay::FULL_REFRESH:
        decision.reason = "explicit_full";
        break;
      case HalDisplay::HALF_REFRESH:
        decision.reason = "explicit_half";
        break;
      case HalDisplay::FAST_REFRESH:
      default:
        decision.reason = "explicit_fast";
        break;
    }
  }

  int nextGhostScore = ghostScore;
  switch (decision.mode) {
    case HalDisplay::FULL_REFRESH:
      nextGhostScore = 0;
      partialsSinceStrongRefresh = 0;
      break;
    case HalDisplay::HALF_REFRESH:
      nextGhostScore = ghostScore / 3;
      partialsSinceStrongRefresh = 0;
      break;
    case HalDisplay::FAST_REFRESH:
    default:
      nextGhostScore += 6 + decision.dirtyTilePercent / 2 + decision.densityDeltaPercent;
      partialsSinceStrongRefresh++;
      break;
  }
  ghostScore = clampGhostScore(nextGhostScore);
  decision.ghostScore = ghostScore;
  decision.partialsSinceStrongRefresh = partialsSinceStrongRefresh;

  hasPreviousFrame = true;
  currentScene = SceneType::Generic;

  return decision;
}
