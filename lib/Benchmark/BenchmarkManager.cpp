#include "BenchmarkManager.h"

#include <BitmapHelpers.h>
#include <EInkDisplay.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#ifndef CROSSPOINT_EMULATED
#include <esp_heap_caps.h>
#endif

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "Bitmap.h"

#ifndef CROSSPOINT_BUILD_ID
#define CROSSPOINT_BUILD_ID CROSSPOINT_VERSION
#endif

class HalPowerManager {
 public:
  uint16_t getBatteryPercentage() const;
};

extern HalPowerManager powerManager;

namespace {

#ifdef BENCHMARK_MODE
static constexpr const char* kBenchRoot = "/bench";
static constexpr const char* kRunsRoot = "/bench/runs";
static constexpr const char* kScreenshotsDirName = "screenshots";
static constexpr uint16_t kDisplayWidth = EInkDisplay::DISPLAY_WIDTH;
static constexpr uint16_t kDisplayHeight = EInkDisplay::DISPLAY_HEIGHT;
static constexpr uint16_t kDisplayWidthBytes = kDisplayWidth / 8;
static constexpr size_t kBufferSize = static_cast<size_t>(kDisplayWidthBytes) * kDisplayHeight;
static constexpr int kTileWidth = 16;
static constexpr int kTileHeight = 16;
static constexpr int kTilesX = (kDisplayWidth + kTileWidth - 1) / kTileWidth;
static constexpr int kTilesY = (kDisplayHeight + kTileHeight - 1) / kTileHeight;
static constexpr int kTileCount = kTilesX * kTilesY;
static constexpr uint8_t kFullRefreshMode = 0;
static constexpr uint8_t kHalfRefreshMode = 1;
static constexpr uint8_t kFastRefreshMode = 2;
static constexpr size_t kCsvLineBufferSize = 1024;
static constexpr size_t kJsonLineBufferSize = 1536;

struct CounterSnapshot {
  uint32_t sdReadCount = 0;
  uint64_t sdReadBytes = 0;
  uint32_t sdWriteCount = 0;
  uint64_t sdWriteBytes = 0;
  uint32_t fastRefreshCount = 0;
  uint32_t halfRefreshCount = 0;
  uint32_t fullRefreshCount = 0;
  uint32_t grayRefreshCount = 0;
  uint64_t busyWaitMs = 0;
  uint32_t dirtyTiles = 0;
  uint32_t dirtyRects = 0;
};

struct PhaseState {
  bool active = false;
  unsigned long startedAtMs = 0;
  CounterSnapshot counters = {};
  uint32_t heapFreeBefore = 0;
  uint32_t largestBlockBefore = 0;
  uint16_t batteryBefore = 0;
  std::string name;
};

struct AdaptiveRefreshSnapshot {
  uint8_t dirtyTilePercent = 0;
  uint8_t densityDeltaPercent = 0;
  uint16_t ghostScore = 0;
  uint8_t partialsSinceStrongRefresh = 0;
};

std::array<uint8_t, kBufferSize> previousFrameBuffer = {};
std::array<uint8_t, kTileCount> dirtyTiles = {};

const char* refreshModeName(const uint8_t refreshMode) {
  switch (refreshMode) {
    case kFullRefreshMode:
      return "full";
    case kHalfRefreshMode:
      return "half";
    case kFastRefreshMode:
    default:
      return "fast";
  }
}

bool appendToBuffer(char* buffer, const size_t capacity, size_t& used, const char* format, ...) {
  if (!buffer || capacity == 0 || used >= capacity) {
    return false;
  }

  va_list args;
  va_start(args, format);
  const int written = vsnprintf(buffer + used, capacity - used, format, args);
  va_end(args);

  if (written <= 0) {
    return false;
  }

  const size_t appended = static_cast<size_t>(written);
  if (appended >= capacity - used) {
    used = capacity - 1;
    buffer[used] = '\0';
    return false;
  }

  used += appended;
  return true;
}

std::string sanitizePathComponent(const char* text) {
  if (!text || !*text) {
    return "unnamed";
  }

  std::string out;
  out.reserve(strlen(text));
  for (const char* p = text; *p; ++p) {
    const char c = *p;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_') {
      out.push_back(c);
    } else {
      out.push_back('-');
    }
  }
  while (!out.empty() && out.back() == '-') {
    out.pop_back();
  }
  return out.empty() ? "unnamed" : out;
}

uint32_t computeDirtyRectCount(const uint8_t* tileFlags) {
  uint32_t rectCount = 0;
  for (int tileY = 0; tileY < kTilesY; ++tileY) {
    bool inRun = false;
    for (int tileX = 0; tileX < kTilesX; ++tileX) {
      const bool dirty = tileFlags[tileY * kTilesX + tileX] != 0;
      if (dirty && !inRun) {
        rectCount++;
        inRun = true;
      } else if (!dirty) {
        inRun = false;
      }
    }
  }
  return rectCount;
}

bool saveFramebufferAsBmp(const char* filename, const uint8_t* framebuffer, const int width, const int height) {
  if (!framebuffer) {
    return false;
  }

  const int phyWidth = height;
  const int phyHeight = width;

  std::string path(filename);
  const size_t lastSlash = path.find_last_of('/');
  if (lastSlash != std::string::npos) {
    const std::string dir = path.substr(0, lastSlash);
    if (!Storage.exists(dir.c_str()) && !Storage.mkdir(dir.c_str())) {
      return false;
    }
  }

  FsFile file;
  if (!Storage.openFileForWrite("BENCH", filename, file)) {
    return false;
  }

  BmpHeader header;
  createBmpHeader(&header, phyWidth, phyHeight);
  if (file.write(reinterpret_cast<uint8_t*>(&header), sizeof(header)) != sizeof(header)) {
    file.close();
    Storage.remove(filename);
    return false;
  }

  const uint32_t rowSizePadded = (phyWidth + 31) / 32 * 4;
  constexpr size_t kMaxRowSize = 64;
  if (rowSizePadded > kMaxRowSize) {
    file.close();
    Storage.remove(filename);
    return false;
  }

  uint8_t rowBuffer[kMaxRowSize];
  memset(rowBuffer, 0, rowSizePadded);

  for (int outY = 0; outY < phyHeight; ++outY) {
    for (int outX = 0; outX < phyWidth; ++outX) {
      const int srcX = width - 1 - outY;
      const int srcY = phyWidth - 1 - outX;
      const int fbIndex = srcY * (width / 8) + (srcX / 8);
      const uint8_t pixel = (framebuffer[fbIndex] >> (7 - (srcX % 8))) & 0x01;
      rowBuffer[outX / 8] |= pixel << (7 - (outX % 8));
    }
    if (file.write(rowBuffer, rowSizePadded) != rowSizePadded) {
      file.close();
      Storage.remove(filename);
      return false;
    }
    memset(rowBuffer, 0, rowSizePadded);
  }

  file.close();
  return true;
}

uint32_t currentLargestBlock() {
#ifdef CROSSPOINT_EMULATED
  return ESP.getFreeHeap();
#else
  return heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
#endif
}

uint16_t currentBatteryPercentage() { return powerManager.getBatteryPercentage(); }

const char* benchmarkEnvironmentName() {
#ifdef CROSSPOINT_EMULATED
  return "emulator";
#else
  return "device";
#endif
}
#endif

}  // namespace

#ifdef BENCHMARK_MODE
struct BenchmarkManager::Impl {
#ifdef BENCHMARK_MODE
  bool runActive = false;
  std::string screenshotDir;
  std::string currentScenario;
  std::string currentPhaseMetadata;
  std::string lastRefreshReason = "unknown";
  const char* lastRefreshMode = "none";
  AdaptiveRefreshSnapshot adaptiveRefresh = {};
  CounterSnapshot totals = {};
  PhaseState currentPhase = {};
  bool previousFrameValid = false;
  FsFile csvFile;
  FsFile jsonlFile;
#endif
};
#endif

#ifdef BENCHMARK_MODE
bool BenchmarkManager::openRunOutputs() {
  if (!impl) {
    return false;
  }

  impl->screenshotDir = runDir + "/" + kScreenshotsDirName;

  Storage.mkdir(kBenchRoot);
  Storage.mkdir(kRunsRoot);
  Storage.mkdir(runDir.c_str());
  Storage.mkdir(impl->screenshotDir.c_str());

  impl->csvFile = Storage.open((runDir + "/results.csv").c_str(), O_CREAT | O_WRITE | O_APPEND);
  impl->jsonlFile = Storage.open((runDir + "/results.jsonl").c_str(), O_CREAT | O_WRITE | O_APPEND);
  if (!impl->csvFile || !impl->jsonlFile) {
    if (impl->csvFile) {
      impl->csvFile.close();
    }
    if (impl->jsonlFile) {
      impl->jsonlFile.close();
    }
    return false;
  }

  if (impl->csvFile.size() == 0) {
    impl->csvFile.print(
        "timestamp_ms,build_id,environment,scenario,phase,duration_ms,heap_free_before,heap_free_after,heap_min,"
        "largest_block_before,largest_block_after,sd_reads,sd_read_bytes,sd_writes,sd_write_bytes,dirty_tiles,"
        "dirty_rects,refresh_mode,full_refresh,fast_refreshes,half_refreshes,full_refreshes,gray_refreshes,"
        "adaptive_dirty_tile_pct,adaptive_density_pct,adaptive_ghost_score,adaptive_partials_since_strong,"
        "busy_wait_ms,battery_before,battery_after,temp_c,metadata\n");
    impl->csvFile.flush();
  }

  const std::string manifestPath = runDir + "/run.json";
  if (!Storage.exists(manifestPath.c_str())) {
    FsFile manifest = Storage.open(manifestPath.c_str(), O_CREAT | O_WRITE | O_TRUNC);
    if (manifest) {
      manifest.print("{\"build_id\":\"");
      manifest.print(CROSSPOINT_BUILD_ID);
      manifest.print("\",\"version\":\"");
      manifest.print(CROSSPOINT_VERSION);
      manifest.print("\",\"environment\":\"");
      manifest.print(benchmarkEnvironmentName());
      manifest.print("\",\"started_ms\":");
      manifest.print(millis());
      manifest.print(",\"screen_width\":");
      manifest.print(kDisplayWidth);
      manifest.print(",\"screen_height\":");
      manifest.print(kDisplayHeight);
      manifest.print(",\"tile_width\":");
      manifest.print(kTileWidth);
      manifest.print(",\"tile_height\":");
      manifest.print(kTileHeight);
      manifest.print("}\n");
      manifest.close();
    }
  }

  return true;
}
#endif

BenchmarkManager& BenchmarkManager::getInstance() {
  static BenchmarkManager instance;
  return instance;
}

BenchmarkManager::BenchmarkManager() {
#ifdef BENCHMARK_MODE
  impl = std::make_unique<Impl>();
#endif
}

BenchmarkManager::~BenchmarkManager() = default;

void BenchmarkManager::beginRun() {
#ifdef BENCHMARK_MODE
  if (!impl || impl->runActive) {
    return;
  }

  runDir =
      std::string(kRunsRoot) + "/run-" + std::to_string(millis()) + "-" + sanitizePathComponent(CROSSPOINT_BUILD_ID);
  if (!openRunOutputs()) {
    runDir.clear();
    return;
  }
  impl->runActive = true;
#endif
}

bool BenchmarkManager::resumeRun(const char* existingRunDir) {
#ifdef BENCHMARK_MODE
  if (!impl || impl->runActive || !existingRunDir || !*existingRunDir) {
    return false;
  }

  runDir = existingRunDir;
  if (!openRunOutputs()) {
    runDir.clear();
    return false;
  }
  impl->runActive = true;
  return true;
#else
  (void)existingRunDir;
  return false;
#endif
}

void BenchmarkManager::endRun() {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive) {
    return;
  }

  if (impl->currentPhase.active) {
    endPhase();
  }
  if (impl->csvFile) {
    impl->csvFile.flush();
    impl->csvFile.close();
  }
  if (impl->jsonlFile) {
    impl->jsonlFile.flush();
    impl->jsonlFile.close();
  }
  impl->runActive = false;
#endif
}

bool BenchmarkManager::isEnabled() const {
#ifdef BENCHMARK_MODE
  return impl && impl->runActive;
#else
  return false;
#endif
}

void BenchmarkManager::beginScenario(const char* scenarioName) {
#ifdef BENCHMARK_MODE
  beginRun();
  if (!impl) {
    return;
  }
  if (impl->currentPhase.active) {
    endPhase();
  }
  impl->currentScenario = scenarioName ? scenarioName : "unknown";
  impl->currentPhaseMetadata.clear();
  impl->lastRefreshReason = "scenario_start";
#else
  (void)scenarioName;
#endif
}

void BenchmarkManager::endScenario() {
#ifdef BENCHMARK_MODE
  if (!impl) {
    return;
  }
  if (impl->currentPhase.active) {
    endPhase();
  }
  impl->currentScenario.clear();
#endif
}

void BenchmarkManager::beginPhase(const char* phaseName) {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive) {
    return;
  }
  if (impl->currentPhase.active) {
    endPhase();
  }

  impl->currentPhase.active = true;
  impl->currentPhase.startedAtMs = millis();
  impl->currentPhase.counters = impl->totals;
  impl->currentPhase.heapFreeBefore = ESP.getFreeHeap();
  impl->currentPhase.largestBlockBefore = currentLargestBlock();
  impl->currentPhase.batteryBefore = currentBatteryPercentage();
  impl->currentPhase.name = phaseName ? phaseName : "phase";
  impl->currentPhaseMetadata.clear();
  impl->adaptiveRefresh = {};
#else
  (void)phaseName;
#endif
}

void BenchmarkManager::endPhase() {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->currentPhase.active) {
    return;
  }

  const unsigned long finishedAtMs = millis();
  const unsigned long durationMs = finishedAtMs - impl->currentPhase.startedAtMs;
  CounterSnapshot delta;
  delta.sdReadCount = impl->totals.sdReadCount - impl->currentPhase.counters.sdReadCount;
  delta.sdReadBytes = impl->totals.sdReadBytes - impl->currentPhase.counters.sdReadBytes;
  delta.sdWriteCount = impl->totals.sdWriteCount - impl->currentPhase.counters.sdWriteCount;
  delta.sdWriteBytes = impl->totals.sdWriteBytes - impl->currentPhase.counters.sdWriteBytes;
  delta.fastRefreshCount = impl->totals.fastRefreshCount - impl->currentPhase.counters.fastRefreshCount;
  delta.halfRefreshCount = impl->totals.halfRefreshCount - impl->currentPhase.counters.halfRefreshCount;
  delta.fullRefreshCount = impl->totals.fullRefreshCount - impl->currentPhase.counters.fullRefreshCount;
  delta.grayRefreshCount = impl->totals.grayRefreshCount - impl->currentPhase.counters.grayRefreshCount;
  delta.busyWaitMs = impl->totals.busyWaitMs - impl->currentPhase.counters.busyWaitMs;
  delta.dirtyTiles = impl->totals.dirtyTiles;
  delta.dirtyRects = impl->totals.dirtyRects;

  const uint32_t heapFreeAfter = ESP.getFreeHeap();
  const uint32_t largestBlockAfter = currentLargestBlock();
  const uint16_t batteryAfter = currentBatteryPercentage();

  if (impl->csvFile && impl->jsonlFile) {
    static char csvLine[kCsvLineBufferSize];
    static char jsonLine[kJsonLineBufferSize];

    size_t csvUsed = 0;
    size_t jsonUsed = 0;

    appendToBuffer(
        csvLine, sizeof(csvLine), csvUsed,
        "%lu,%s,%s,%s,%s,%lu,%u,%u,%u,%u,%u,%u,%llu,%u,%llu,%u,%u,%s,%d,%u,%u,%u,%u,%u,%u,%u,%u,%llu,%u,%u,%d,%s\n",
        finishedAtMs, CROSSPOINT_BUILD_ID, benchmarkEnvironmentName(), impl->currentScenario.c_str(),
        impl->currentPhase.name.c_str(), durationMs, impl->currentPhase.heapFreeBefore, heapFreeAfter,
        ESP.getMinFreeHeap(), impl->currentPhase.largestBlockBefore, largestBlockAfter, delta.sdReadCount,
        static_cast<unsigned long long>(delta.sdReadBytes), delta.sdWriteCount,
        static_cast<unsigned long long>(delta.sdWriteBytes), delta.dirtyTiles, delta.dirtyRects,
        impl->lastRefreshMode, delta.fullRefreshCount > 0 ? 1 : 0, delta.fastRefreshCount, delta.halfRefreshCount,
        delta.fullRefreshCount, delta.grayRefreshCount, impl->adaptiveRefresh.dirtyTilePercent,
        impl->adaptiveRefresh.densityDeltaPercent, impl->adaptiveRefresh.ghostScore,
        impl->adaptiveRefresh.partialsSinceStrongRefresh, static_cast<unsigned long long>(delta.busyWaitMs),
        impl->currentPhase.batteryBefore, batteryAfter, -1, impl->currentPhaseMetadata.c_str());
    impl->csvFile.write(csvLine, csvUsed);
    impl->csvFile.flush();

    appendToBuffer(jsonLine, sizeof(jsonLine), jsonUsed,
                   "{\"timestamp_ms\":%lu,\"build_id\":\"%s\",\"environment\":\"%s\",\"scenario\":\"%s\","
                   "\"phase\":\"%s\",\"duration_ms\":%lu,\"heap_free_before\":%u,\"heap_free_after\":%u,"
                   "\"heap_min\":%u,\"largest_block_before\":%u,\"largest_block_after\":%u,\"sd_reads\":%u,"
                   "\"sd_read_bytes\":%llu,\"sd_writes\":%u,\"sd_write_bytes\":%llu,\"dirty_tiles\":%u,"
                   "\"dirty_rects\":%u,\"refresh_mode\":\"%s\",\"refresh_reason\":\"%s\",\"full_refresh\":%s,"
                   "\"fast_refreshes\":%u,\"half_refreshes\":%u,\"full_refreshes\":%u,\"gray_refreshes\":%u,"
                   "\"adaptive_dirty_tile_pct\":%u,\"adaptive_density_pct\":%u,\"adaptive_ghost_score\":%u,"
                   "\"adaptive_partials_since_strong\":%u,\"busy_wait_ms\":%llu,\"battery_before\":%u,"
                   "\"battery_after\":%u,\"temp_c\":-1,"
                   "\"metadata\":\"%s\"}\n",
                   finishedAtMs, CROSSPOINT_BUILD_ID, benchmarkEnvironmentName(), impl->currentScenario.c_str(),
                   impl->currentPhase.name.c_str(), durationMs, impl->currentPhase.heapFreeBefore, heapFreeAfter,
                   ESP.getMinFreeHeap(), impl->currentPhase.largestBlockBefore, largestBlockAfter, delta.sdReadCount,
                   static_cast<unsigned long long>(delta.sdReadBytes), delta.sdWriteCount,
                   static_cast<unsigned long long>(delta.sdWriteBytes), delta.dirtyTiles, delta.dirtyRects,
                   impl->lastRefreshMode, impl->lastRefreshReason.c_str(),
                   delta.fullRefreshCount > 0 ? "true" : "false", delta.fastRefreshCount, delta.halfRefreshCount,
                   delta.fullRefreshCount, delta.grayRefreshCount, impl->adaptiveRefresh.dirtyTilePercent,
                   impl->adaptiveRefresh.densityDeltaPercent, impl->adaptiveRefresh.ghostScore,
                   impl->adaptiveRefresh.partialsSinceStrongRefresh, static_cast<unsigned long long>(delta.busyWaitMs),
                   impl->currentPhase.batteryBefore, batteryAfter, impl->currentPhaseMetadata.c_str());
    impl->jsonlFile.write(jsonLine, jsonUsed);
    impl->jsonlFile.flush();
  }

  impl->currentPhase = {};
  impl->currentPhaseMetadata.clear();
#endif
}

void BenchmarkManager::noteStorageRead(const size_t bytes) {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive) {
    return;
  }
  impl->totals.sdReadCount++;
  impl->totals.sdReadBytes += bytes;
#else
  (void)bytes;
#endif
}

void BenchmarkManager::noteStorageWrite(const size_t bytes) {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive) {
    return;
  }
  impl->totals.sdWriteCount++;
  impl->totals.sdWriteBytes += bytes;
#else
  (void)bytes;
#endif
}

void BenchmarkManager::noteDisplayBuffer(const uint8_t refreshMode, const bool turnOffScreen) {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive) {
    return;
  }

  switch (refreshMode) {
    case kFullRefreshMode:
      impl->totals.fullRefreshCount++;
      break;
    case kHalfRefreshMode:
      impl->totals.halfRefreshCount++;
      break;
    case kFastRefreshMode:
    default:
      impl->totals.fastRefreshCount++;
      break;
  }

  impl->lastRefreshMode = refreshModeName(refreshMode);
  if (turnOffScreen) {
    impl->lastRefreshReason = "turn_off";
  }
#else
  (void)refreshMode;
  (void)turnOffScreen;
#endif
}

void BenchmarkManager::noteDisplayGrayBuffer() {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive) {
    return;
  }
  impl->totals.grayRefreshCount++;
  impl->lastRefreshMode = "gray";
#endif
}

void BenchmarkManager::noteDisplayBusyWait(const unsigned long busyWaitMs) {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive) {
    return;
  }
  impl->totals.busyWaitMs += busyWaitMs;
#else
  (void)busyWaitMs;
#endif
}

void BenchmarkManager::noteRefreshReason(const char* reason) {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive || !reason || !*reason) {
    return;
  }
  impl->lastRefreshReason = reason;
#else
  (void)reason;
#endif
}

void BenchmarkManager::noteAdaptiveRefresh(const uint8_t dirtyTilePercent, const uint8_t densityDeltaPercent,
                                           const uint16_t ghostScore, const uint8_t partialsSinceStrongRefresh) {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive) {
    return;
  }
  impl->adaptiveRefresh.dirtyTilePercent = dirtyTilePercent;
  impl->adaptiveRefresh.densityDeltaPercent = densityDeltaPercent;
  impl->adaptiveRefresh.ghostScore = ghostScore;
  impl->adaptiveRefresh.partialsSinceStrongRefresh = partialsSinceStrongRefresh;
#else
  (void)dirtyTilePercent;
  (void)densityDeltaPercent;
  (void)ghostScore;
  (void)partialsSinceStrongRefresh;
#endif
}

void BenchmarkManager::noteScenarioMetadata(const char* key, const char* value) {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive || !key || !*key) {
    return;
  }

  if (!impl->currentPhaseMetadata.empty()) {
    impl->currentPhaseMetadata += ';';
  }
  impl->currentPhaseMetadata += key;
  impl->currentPhaseMetadata += '=';
  impl->currentPhaseMetadata += value ? value : "";
#else
  (void)key;
  (void)value;
#endif
}

void BenchmarkManager::captureFramebufferDiff(const uint8_t* framebuffer, const size_t size) {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive || !framebuffer || size != kBufferSize) {
    return;
  }

  memset(dirtyTiles.data(), 0, dirtyTiles.size());
  uint32_t dirtyTileCount = 0;

  for (uint16_t y = 0; y < kDisplayHeight; ++y) {
    const int tileY = y / kTileHeight;
    const size_t rowOffset = static_cast<size_t>(y) * kDisplayWidthBytes;
    for (uint16_t byteX = 0; byteX < kDisplayWidthBytes; ++byteX) {
      const size_t index = rowOffset + byteX;
      if (impl->previousFrameValid && previousFrameBuffer[index] == framebuffer[index]) {
        continue;
      }

      const int pixelXStart = static_cast<int>(byteX) * 8;
      const int firstTileX = pixelXStart / kTileWidth;
      const int lastTileX = std::min(kTilesX - 1, (pixelXStart + 7) / kTileWidth);
      for (int tileX = firstTileX; tileX <= lastTileX; ++tileX) {
        const int tileIndex = tileY * kTilesX + tileX;
        if (!dirtyTiles[tileIndex]) {
          dirtyTiles[tileIndex] = 1;
          dirtyTileCount++;
        }
      }
    }
  }

  impl->totals.dirtyTiles = dirtyTileCount;
  impl->totals.dirtyRects = computeDirtyRectCount(dirtyTiles.data());
  memcpy(previousFrameBuffer.data(), framebuffer, size);
  impl->previousFrameValid = true;
#else
  (void)framebuffer;
  (void)size;
#endif
}

bool BenchmarkManager::saveCheckpointScreenshot(GfxRenderer& renderer, const char* checkpointLabel) {
#ifdef BENCHMARK_MODE
  if (!impl || !impl->runActive || impl->currentScenario.empty()) {
    return false;
  }

  const std::string filename = impl->screenshotDir + "/" + sanitizePathComponent(impl->currentScenario.c_str()) + "-" +
                               sanitizePathComponent(checkpointLabel ? checkpointLabel : "checkpoint") + ".bmp";
  return saveFramebufferAsBmp(filename.c_str(), renderer.getFrameBuffer(), kDisplayWidth, kDisplayHeight);
#else
  (void)renderer;
  (void)checkpointLabel;
  return false;
#endif
}
