#pragma once

#include <Arduino.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

class GfxRenderer;

class BenchmarkManager {
 public:
  static BenchmarkManager& getInstance();

  void beginRun();
  bool resumeRun(const char* existingRunDir);
  void endRun();
  bool isEnabled() const;

  const std::string& getRunDir() const { return runDir; }

  void beginScenario(const char* scenarioName);
  void endScenario();

  void beginPhase(const char* phaseName);
  void endPhase();

  void noteStorageRead(size_t bytes);
  void noteStorageWrite(size_t bytes);
  void noteDisplayBuffer(uint8_t refreshMode, bool turnOffScreen);
  void noteDisplayGrayBuffer();
  void noteDisplayBusyWait(unsigned long busyWaitMs);
  void noteRefreshReason(const char* reason);
  void noteAdaptiveRefresh(uint8_t dirtyTilePercent, uint8_t densityDeltaPercent, uint16_t ghostScore,
                           uint8_t partialsSinceStrongRefresh);
  void noteScenarioMetadata(const char* key, const char* value);
  void captureFramebufferDiff(const uint8_t* framebuffer, size_t size);

  bool saveCheckpointScreenshot(GfxRenderer& renderer, const char* checkpointLabel);

 private:
  BenchmarkManager();
  ~BenchmarkManager();
  BenchmarkManager(const BenchmarkManager&) = delete;
  BenchmarkManager& operator=(const BenchmarkManager&) = delete;

  std::string runDir;

#ifdef BENCHMARK_MODE
  struct Impl;
  std::unique_ptr<Impl> impl;
  bool openRunOutputs();
#endif
};

#define BENCHMARK BenchmarkManager::getInstance()
