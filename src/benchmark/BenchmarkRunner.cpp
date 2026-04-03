#include "BenchmarkRunner.h"

#include <Arduino.h>
#include <BenchmarkManager.h>
#include <Epub.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Txt.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

#include "../CrossPointSettings.h"
#include "../MappedInputManager.h"
#include "../activities/home/FileBrowserActivity.h"
#include "../activities/reader/EpubReaderActivity.h"
#include "../activities/reader/ReaderBookState.h"
#include "../activities/reader/TxtReaderActivity.h"
#include "../fontIds.h"

extern HalDisplay display;

namespace BenchmarkRunner {

#ifdef BENCHMARK_MODE

namespace {

constexpr char MODULE[] = "BENCH";
constexpr char kCorpusRoot[] = "/bench/corpus";
constexpr char kLibraryRoot[] = "/bench/corpus/library";
constexpr char kLargeTextEpub[] = "/bench/corpus/books/large-text.epub";
constexpr char kImageHeavyEpub[] = "/bench/corpus/books/image-heavy.epub";
constexpr char kMixedPagesEpub[] = "/bench/corpus/books/mixed-pages.epub";
constexpr char kLargeTxt[] = "/bench/corpus/books/large-text.txt";
constexpr char kBenchmarkConfigPath[] = "/bench/config.txt";
constexpr char kResumeStatePath[] = "/bench/resume_state.bin";
constexpr uint32_t kResumeMagic = 0x42454E43;  // BENC
constexpr uint16_t kResumeVersion = 1;
constexpr int kSleepWakeCycles = 10;
constexpr int kReadingDayTurns = 100;
constexpr int kReadingDayExtraTurns = 20;
constexpr int kReadingDayBrowseMoves = 12;
constexpr uint16_t kStatusY = 280;
constexpr uint16_t kSubStatusY = 330;

enum ScenarioFlag : uint32_t {
  ScenarioColdOpenLargeEpub = 1u << 0,
  ScenarioWarmOpenLargeEpub = 1u << 1,
  ScenarioTurn20TextPages = 1u << 2,
  ScenarioTurn20ImageHeavyPages = 1u << 3,
  ScenarioChapterJumpForwardBack = 1u << 4,
  ScenarioNavigate100MenuMoves = 1u << 5,
  ScenarioSettingsChangeRoundtrip = 1u << 6,
  ScenarioSleepWake10Cycles = 1u << 7,
  ScenarioReadingDaySimulation = 1u << 8,
  ScenarioGhost50TurnsText = 1u << 9,
  ScenarioGhost50TurnsMixed = 1u << 10,
  ScenarioRepeatedPartialSameRegion = 1u << 11,
  ScenarioWarmOpenLargeTxt = 1u << 12,
};

constexpr uint32_t kEmulatorPriorityScenarioMask = ScenarioTurn20TextPages | ScenarioTurn20ImageHeavyPages |
                                                   ScenarioNavigate100MenuMoves | ScenarioSleepWake10Cycles |
                                                   ScenarioGhost50TurnsText;
constexpr uint32_t kDevicePriorityScenarioMask =
    ScenarioTurn20TextPages | ScenarioNavigate100MenuMoves | ScenarioSettingsChangeRoundtrip;
constexpr uint32_t kFullScenarioMask =
    ScenarioColdOpenLargeEpub | ScenarioWarmOpenLargeEpub | ScenarioTurn20TextPages | ScenarioTurn20ImageHeavyPages |
    ScenarioChapterJumpForwardBack | ScenarioNavigate100MenuMoves | ScenarioSettingsChangeRoundtrip |
    ScenarioSleepWake10Cycles | ScenarioReadingDaySimulation | ScenarioGhost50TurnsText | ScenarioGhost50TurnsMixed |
    ScenarioRepeatedPartialSameRegion | ScenarioWarmOpenLargeTxt;

enum class ResumeKind : uint8_t {
  None = 0,
  SleepWake = 1,
};

struct ResumeState {
  uint32_t magic = kResumeMagic;
  uint16_t version = kResumeVersion;
  uint8_t kind = static_cast<uint8_t>(ResumeKind::None);
  uint8_t cycleIndex = 0;
  char runDir[160] = {};
};

struct BenchmarkBaselineSettings {
  uint8_t orientation = CrossPointSettings::PORTRAIT;
  uint8_t fontFamily = CrossPointSettings::BOOKERLY;
  uint8_t fontSize = CrossPointSettings::MEDIUM;
  uint8_t lineSpacing = CrossPointSettings::NORMAL;
  uint8_t paragraphAlignment = CrossPointSettings::JUSTIFIED;
  uint8_t extraParagraphSpacing = 1;
  uint8_t screenMargin = 5;
  uint8_t hyphenationEnabled = 0;
  uint8_t embeddedStyle = 1;
  uint8_t textAntiAliasing = 1;
  uint8_t imageRendering = CrossPointSettings::IMAGES_DISPLAY;
  uint8_t refreshFrequency = CrossPointSettings::REFRESH_15;
  uint8_t shortPwrBtn = CrossPointSettings::IGNORE;
  uint8_t longPressChapterSkip = 1;
};

struct BenchmarkRuntimeConfig {
  uint32_t enabledScenarios =
#ifdef CROSSPOINT_EMULATED
      kEmulatorPriorityScenarioMask;
#else
      kDevicePriorityScenarioMask;
#endif
  bool scenarioListExplicit = false;
};

struct PhaseScope {
  explicit PhaseScope(const char* name) { BENCHMARK.beginPhase(name); }
  ~PhaseScope() { BENCHMARK.endPhase(); }
};

void resetEpubState(const char* path, bool clearCache);
void resetTxtState(const char* path, bool clearIndexCache);

struct EpubSession {
  GfxRenderer& renderer;
  MappedInputManager& mappedInput;
  std::unique_ptr<EpubReaderActivity> reader;

  bool open(const char* path, const bool clearCache) {
    close();
    resetEpubState(path, clearCache);

    auto epub = std::make_unique<Epub>(path, "/.crosspoint");
    if (!epub->load(true, SETTINGS.embeddedStyle == 0)) {
      LOG_ERR(MODULE, "Failed to load EPUB corpus book: %s", path);
      return false;
    }

    reader = std::make_unique<EpubReaderActivity>(renderer, mappedInput, std::move(epub));
    reader->onEnter();
    return reader->benchRender();
  }

  void close() {
    if (reader) {
      reader->onExit();
      reader.reset();
    }
  }

  ~EpubSession() { close(); }
};

struct TxtSession {
  GfxRenderer& renderer;
  MappedInputManager& mappedInput;
  std::unique_ptr<TxtReaderActivity> reader;

  bool open(const char* path, const bool clearIndexCache) {
    close();
    resetTxtState(path, clearIndexCache);

    auto txt = std::make_unique<Txt>(path, "/.crosspoint");
    if (!txt->load()) {
      LOG_ERR(MODULE, "Failed to load TXT corpus book: %s", path);
      return false;
    }

    reader = std::make_unique<TxtReaderActivity>(renderer, mappedInput, std::move(txt));
    reader->onEnter();
    return reader->benchRender();
  }

  void close() {
    if (reader) {
      reader->onExit();
      reader.reset();
    }
  }

  ~TxtSession() { close(); }
};

bool active = false;
GfxRenderer* activeRenderer = nullptr;
HalGPIO* activeGpio = nullptr;
MappedInputManager* activeMappedInput = nullptr;
BenchmarkRuntimeConfig runtimeConfig = {};

void drawStatusMessage(const GfxRenderer& renderer, const char* headline, const char* detail = nullptr,
                       const bool turnOffScreen = false) {
  renderer.clearScreen();
  renderer.drawCenteredText(UI_12_FONT_ID, kStatusY, headline ? headline : tr(STR_LOADING), true, EpdFontFamily::BOLD);
  if (detail && *detail) {
    renderer.drawCenteredText(UI_10_FONT_ID, kSubStatusY, detail);
  }
  BENCHMARK.noteRefreshReason(turnOffScreen ? "benchmark_sleep_status" : "benchmark_status");
  renderer.displayBuffer(HalDisplay::HALF_REFRESH, turnOffScreen);
}

void abortBenchmarkRun(const char* failurePoint) {
  LOG_ERR(MODULE, "Benchmark scenario failed: %s", failurePoint ? failurePoint : "unknown");
  BENCHMARK.endRun();
  if (activeRenderer) {
    drawStatusMessage(*activeRenderer, tr(STR_ERROR_GENERAL_FAILURE), BENCHMARK.getRunDir().c_str());
  }
#ifdef CROSSPOINT_EMULATED
  delay(250);
  std::_Exit(2);
#else
  active = false;
#endif
}

bool requireScenario(const bool ok, const char* scenarioName) {
  if (ok) {
    return true;
  }
  abortBenchmarkRun(scenarioName);
  return false;
}

bool runScenario(bool (*scenarioFn)(), const char* scenarioName) {
  if (!scenarioFn) {
    abortBenchmarkRun(scenarioName);
    return false;
  }
  LOG_INF(MODULE, "Running benchmark scenario: %s", scenarioName ? scenarioName : "unknown");
  return requireScenario(scenarioFn(), scenarioName);
}

void applyBenchmarkBaselineSettings() {
  static constexpr BenchmarkBaselineSettings kBaseline = {};
  SETTINGS.orientation = kBaseline.orientation;
  SETTINGS.fontFamily = kBaseline.fontFamily;
  SETTINGS.fontSize = kBaseline.fontSize;
  SETTINGS.lineSpacing = kBaseline.lineSpacing;
  SETTINGS.paragraphAlignment = kBaseline.paragraphAlignment;
  SETTINGS.extraParagraphSpacing = kBaseline.extraParagraphSpacing;
  SETTINGS.screenMargin = kBaseline.screenMargin;
  SETTINGS.hyphenationEnabled = kBaseline.hyphenationEnabled;
  SETTINGS.embeddedStyle = kBaseline.embeddedStyle;
  SETTINGS.textAntiAliasing = kBaseline.textAntiAliasing;
  SETTINGS.imageRendering = kBaseline.imageRendering;
  SETTINGS.refreshFrequency = kBaseline.refreshFrequency;
  SETTINGS.shortPwrBtn = kBaseline.shortPwrBtn;
  SETTINGS.longPressChapterSkip = kBaseline.longPressChapterSkip;
}

bool corpusExists() {
  return Storage.exists(kCorpusRoot) && Storage.exists(kLargeTextEpub) && Storage.exists(kImageHeavyEpub) &&
         Storage.exists(kMixedPagesEpub) && Storage.exists(kLargeTxt) && Storage.exists(kLibraryRoot);
}

std::string trimConfigValue(std::string value) {
  const auto start = value.find_first_not_of(" \t\r\n");
  if (start == std::string::npos) {
    return {};
  }
  const auto end = value.find_last_not_of(" \t\r\n");
  return value.substr(start, end - start + 1);
}

void applyScenarioSet(BenchmarkRuntimeConfig& config, const std::string& name) {
  if (name == "full") {
    config.enabledScenarios = kFullScenarioMask;
    config.scenarioListExplicit = false;
  } else if (name == "priority") {
    config.enabledScenarios =
#ifdef CROSSPOINT_EMULATED
        kEmulatorPriorityScenarioMask;
#else
        kDevicePriorityScenarioMask;
#endif
    config.scenarioListExplicit = false;
  }
}

void enableScenarioByName(BenchmarkRuntimeConfig& config, const std::string& name) {
  uint32_t flag = 0;
  if (name == "cold_open_large_epub") {
    flag = ScenarioColdOpenLargeEpub;
  } else if (name == "warm_open_large_epub") {
    flag = ScenarioWarmOpenLargeEpub;
  } else if (name == "turn_20_text_pages") {
    flag = ScenarioTurn20TextPages;
  } else if (name == "turn_20_image_heavy_pages") {
    flag = ScenarioTurn20ImageHeavyPages;
  } else if (name == "chapter_jump_forward_back") {
    flag = ScenarioChapterJumpForwardBack;
  } else if (name == "navigate_100_menu_moves") {
    flag = ScenarioNavigate100MenuMoves;
  } else if (name == "settings_change_roundtrip") {
    flag = ScenarioSettingsChangeRoundtrip;
  } else if (name == "sleep_wake_10_cycles") {
    flag = ScenarioSleepWake10Cycles;
  } else if (name == "reading_day_simulation") {
    flag = ScenarioReadingDaySimulation;
  } else if (name == "ghost_50_turns_text") {
    flag = ScenarioGhost50TurnsText;
  } else if (name == "ghost_50_turns_mixed") {
    flag = ScenarioGhost50TurnsMixed;
  } else if (name == "repeated_partial_same_region") {
    flag = ScenarioRepeatedPartialSameRegion;
  } else if (name == "warm_open_large_txt") {
    flag = ScenarioWarmOpenLargeTxt;
  }

  if (flag == 0) {
    LOG_ERR(MODULE, "Unknown benchmark scenario in config: %s", name.c_str());
    return;
  }

  if (!config.scenarioListExplicit) {
    config.enabledScenarios = 0;
    config.scenarioListExplicit = true;
  }
  config.enabledScenarios |= flag;
}

BenchmarkRuntimeConfig loadBenchmarkRuntimeConfig() {
  BenchmarkRuntimeConfig config = {};
  if (!Storage.exists(kBenchmarkConfigPath)) {
    return config;
  }

  const String rawConfig = Storage.readFile(kBenchmarkConfigPath);
  if (rawConfig.length() == 0) {
    return config;
  }

  std::string text = rawConfig.c_str();
  size_t lineStart = 0;
  while (lineStart < text.size()) {
    size_t lineEnd = text.find('\n', lineStart);
    if (lineEnd == std::string::npos) {
      lineEnd = text.size();
    }

    std::string line = trimConfigValue(text.substr(lineStart, lineEnd - lineStart));
    if (!line.empty() && line[0] != '#') {
      const size_t equalsPos = line.find('=');
      if (equalsPos != std::string::npos) {
        const std::string key = trimConfigValue(line.substr(0, equalsPos));
        const std::string value = trimConfigValue(line.substr(equalsPos + 1));
        if (key == "scenario_set") {
          applyScenarioSet(config, value);
        } else if (key == "scenario") {
          enableScenarioByName(config, value);
        }
      }
    }

    lineStart = lineEnd + 1;
  }

  return config;
}

bool shouldRunScenario(const uint32_t scenarioFlag) { return (runtimeConfig.enabledScenarios & scenarioFlag) != 0; }

void resetEpubState(const char* path, const bool clearCache) {
  Epub cacheKey(path, "/.crosspoint");
  if (clearCache) {
    cacheKey.clearCache();
  }
  Storage.remove((cacheKey.getCachePath() + "/progress.bin").c_str());
  Storage.remove(ReaderBookStateStore::getStatePath(cacheKey.getCachePath()).c_str());
}

void resetTxtState(const char* path, const bool clearIndexCache) {
  Txt cacheKey(path, "/.crosspoint");
  if (clearIndexCache) {
    Storage.removeDir(cacheKey.getCachePath().c_str());
  }
  Storage.remove((cacheKey.getCachePath() + "/progress.bin").c_str());
  Storage.remove((cacheKey.getCachePath() + "/index.bin").c_str());
  Storage.remove((cacheKey.getCachePath() + "/cover.bmp").c_str());
  Storage.remove(ReaderBookStateStore::getStatePath(cacheKey.getCachePath()).c_str());
}

bool loadResumeState(ResumeState& state) {
  memset(&state, 0, sizeof(state));

  FsFile file;
  if (!Storage.openFileForRead(MODULE, kResumeStatePath, file)) {
    return false;
  }

  const int bytesRead = file.read(reinterpret_cast<uint8_t*>(&state), sizeof(state));
  file.close();
  if (bytesRead != static_cast<int>(sizeof(state))) {
    return false;
  }
  if (state.magic != kResumeMagic || state.version != kResumeVersion) {
    return false;
  }
  return true;
}

bool saveResumeState(const ResumeState& state) {
  FsFile file;
  if (!Storage.openFileForWrite(MODULE, kResumeStatePath, file)) {
    return false;
  }
  const bool ok = file.write(reinterpret_cast<const uint8_t*>(&state), sizeof(state)) == sizeof(state);
  file.close();
  return ok;
}

void clearResumeState() { Storage.remove(kResumeStatePath); }

void fillRunDir(ResumeState& state, const std::string& runDir) {
  memset(state.runDir, 0, sizeof(state.runDir));
  strncpy(state.runDir, runDir.c_str(), sizeof(state.runDir) - 1);
}

bool turnEpubPages(EpubReaderActivity& reader, const int pageTurns, const std::array<int, 4>& checkpoints) {
  for (int i = 1; i <= pageTurns; i++) {
    char phaseName[32];
    snprintf(phaseName, sizeof(phaseName), "page_turn_%02d", i);
    {
      PhaseScope phase(phaseName);
      BENCHMARK.noteScenarioMetadata("kind", "page_turn");
      if (!reader.benchTurnPage(true)) {
        return false;
      }
    }

    if (std::find(checkpoints.begin(), checkpoints.end(), i) != checkpoints.end()) {
      char label[24];
      snprintf(label, sizeof(label), "page-%02d", i);
      BENCHMARK.saveCheckpointScreenshot(*activeRenderer, label);
    }
  }
  return true;
}

bool turnTxtPages(TxtReaderActivity& reader, const int pageTurns) {
  for (int i = 1; i <= pageTurns; i++) {
    char phaseName[32];
    snprintf(phaseName, sizeof(phaseName), "txt_turn_%02d", i);
    PhaseScope phase(phaseName);
    BENCHMARK.noteScenarioMetadata("kind", "page_turn");
    if (!reader.benchTurnPage(true)) {
      return false;
    }
  }
  return true;
}

bool runColdOpenLargeEpub() {
  BENCHMARK.beginScenario("cold_open_large_epub");
  BENCHMARK.noteScenarioMetadata("book", "large_text_epub");
  BENCHMARK.noteScenarioMetadata("cache", "cold");

  EpubSession session{*activeRenderer, *activeMappedInput};
  {
    PhaseScope phase("open_render");
    if (!session.open(kLargeTextEpub, true)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "initial");
  BENCHMARK.endScenario();
  return true;
}

bool runWarmOpenLargeEpub() {
  BENCHMARK.beginScenario("warm_open_large_epub");
  BENCHMARK.noteScenarioMetadata("book", "large_text_epub");
  BENCHMARK.noteScenarioMetadata("cache", "warm");

  EpubSession session{*activeRenderer, *activeMappedInput};
  {
    PhaseScope phase("open_render");
    if (!session.open(kLargeTextEpub, false)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "initial");
  BENCHMARK.endScenario();
  return true;
}

bool runTurn20TextPages() {
  BENCHMARK.beginScenario("turn_20_text_pages");
  BENCHMARK.noteScenarioMetadata("page_type", "text");
  BENCHMARK.noteScenarioMetadata("book", "large_text_epub");

  EpubSession session{*activeRenderer, *activeMappedInput};
  {
    PhaseScope phase("open_render");
    if (!session.open(kLargeTextEpub, false)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "initial");
  const bool ok = turnEpubPages(*session.reader, 20, {10, 20, -1, -1});
  BENCHMARK.endScenario();
  return ok;
}

bool runTurn20ImageHeavyPages() {
  BENCHMARK.beginScenario("turn_20_image_heavy_pages");
  BENCHMARK.noteScenarioMetadata("page_type", "image");
  BENCHMARK.noteScenarioMetadata("book", "image_heavy_epub");

  EpubSession session{*activeRenderer, *activeMappedInput};
  {
    PhaseScope phase("open_render");
    if (!session.open(kImageHeavyEpub, true)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "initial");
  const bool ok = turnEpubPages(*session.reader, 20, {10, 20, -1, -1});
  BENCHMARK.endScenario();
  return ok;
}

bool runChapterJumpForwardBack() {
  BENCHMARK.beginScenario("chapter_jump_forward_back");
  BENCHMARK.noteScenarioMetadata("book", "large_text_epub");

  EpubSession session{*activeRenderer, *activeMappedInput};
  {
    PhaseScope phase("open_render");
    if (!session.open(kLargeTextEpub, false)) {
      BENCHMARK.endScenario();
      return false;
    }
  }

  const int currentSpine = session.reader->benchGetCurrentSpineIndex();
  const int targetSpine = std::min(currentSpine + 1, session.reader->benchGetSpineCount() - 1);
  {
    PhaseScope phase("jump_forward");
    BENCHMARK.noteScenarioMetadata("kind", "chapter_jump");
    if (!session.reader->benchJumpToChapter(targetSpine)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "after-forward");
  {
    PhaseScope phase("jump_back");
    BENCHMARK.noteScenarioMetadata("kind", "chapter_jump");
    if (!session.reader->benchJumpToChapter(currentSpine)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "after-back");
  BENCHMARK.endScenario();
  return true;
}

bool runNavigate100MenuMoves() {
  BENCHMARK.beginScenario("navigate_100_menu_moves");
  BENCHMARK.noteScenarioMetadata("surface", "file_browser");

  FileBrowserActivity browser(*activeRenderer, *activeMappedInput, kLibraryRoot);
  browser.onEnter();
  {
    PhaseScope phase("open_render");
    browser.benchRender();
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "initial");

  for (int i = 1; i <= 100; i++) {
    char phaseName[32];
    snprintf(phaseName, sizeof(phaseName), "menu_move_%03d", i);
    {
      PhaseScope phase(phaseName);
      BENCHMARK.noteScenarioMetadata("kind", "menu_move");
      browser.benchMoveSelection(1);
      browser.benchRender();
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "after-100");
  browser.onExit();
  BENCHMARK.endScenario();
  return true;
}

bool runSettingsChangeRoundtrip() {
  BENCHMARK.beginScenario("settings_change_roundtrip");
  BENCHMARK.noteScenarioMetadata("setting", "orientation");
  BENCHMARK.noteScenarioMetadata("book", "large_text_epub");

  EpubSession session{*activeRenderer, *activeMappedInput};
  {
    PhaseScope phase("open_render");
    if (!session.open(kLargeTextEpub, false)) {
      BENCHMARK.endScenario();
      return false;
    }
  }

  {
    PhaseScope phase("change_landscape");
    if (!session.reader->benchApplyOrientation(CrossPointSettings::LANDSCAPE_CW)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "landscape");
  {
    PhaseScope phase("return_portrait");
    if (!session.reader->benchApplyOrientation(CrossPointSettings::PORTRAIT)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "portrait");
  BENCHMARK.endScenario();
  return true;
}

bool runGhost50TurnsText() {
  BENCHMARK.beginScenario("ghost_50_turns_text");
  BENCHMARK.noteScenarioMetadata("page_type", "text");
  BENCHMARK.noteScenarioMetadata("book", "large_text_epub");

  EpubSession session{*activeRenderer, *activeMappedInput};
  {
    PhaseScope phase("open_render");
    if (!session.open(kLargeTextEpub, false)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "initial");
  const bool ok = turnEpubPages(*session.reader, 50, {10, 20, 50, -1});
  BENCHMARK.endScenario();
  return ok;
}

bool runGhost50TurnsMixed() {
  BENCHMARK.beginScenario("ghost_50_turns_mixed");
  BENCHMARK.noteScenarioMetadata("page_type", "mixed");
  BENCHMARK.noteScenarioMetadata("book", "mixed_pages_epub");

  EpubSession session{*activeRenderer, *activeMappedInput};
  {
    PhaseScope phase("open_render");
    if (!session.open(kMixedPagesEpub, true)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "initial");
  const bool ok = turnEpubPages(*session.reader, 50, {10, 20, 50, -1});
  BENCHMARK.endScenario();
  return ok;
}

bool runRepeatedPartialSameRegion() {
  BENCHMARK.beginScenario("repeated_partial_same_region");
  BENCHMARK.noteScenarioMetadata("surface", "same_region_counter");

  constexpr int boxX = 340;
  constexpr int boxY = 80;
  constexpr int boxW = 110;
  constexpr int boxH = 64;
  char label[16];

  {
    PhaseScope phase("initial_render");
    activeRenderer->clearScreen();
    activeRenderer->drawCenteredText(UI_12_FONT_ID, 180, tr(STR_BENCHMARK_RUNNING), true, EpdFontFamily::BOLD);
    activeRenderer->drawCenteredText(UI_10_FONT_ID, 220, "partial-region stress");
    activeRenderer->fillRect(boxX, boxY, boxW, boxH, false);
    BENCHMARK.noteRefreshReason("partial_region_initial");
    activeRenderer->displayBuffer(HalDisplay::HALF_REFRESH);
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "initial");

  for (int i = 1; i <= 50; i++) {
    snprintf(label, sizeof(label), "%02d", i);
    char phaseName[32];
    snprintf(phaseName, sizeof(phaseName), "partial_update_%02d", i);
    {
      PhaseScope phase(phaseName);
      BENCHMARK.noteScenarioMetadata("kind", "partial_region");
      activeRenderer->fillRect(boxX, boxY, boxW, boxH, true);
      activeRenderer->drawRect(boxX, boxY, boxW, boxH, true);
      activeRenderer->drawText(UI_12_FONT_ID, boxX + 36, boxY + 22, label);
      BENCHMARK.noteRefreshReason("partial_region_fast");
      activeRenderer->displayBuffer(HalDisplay::FAST_REFRESH);
    }
    if (i == 10 || i == 20 || i == 50) {
      char checkpoint[24];
      snprintf(checkpoint, sizeof(checkpoint), "update-%02d", i);
      BENCHMARK.saveCheckpointScreenshot(*activeRenderer, checkpoint);
    }
  }

  BENCHMARK.endScenario();
  return true;
}

bool runTxtWarmOpen() {
  BENCHMARK.beginScenario("warm_open_large_txt");
  BENCHMARK.noteScenarioMetadata("book", "large_text_txt");

  TxtSession session{*activeRenderer, *activeMappedInput};
  {
    PhaseScope phase("open_render");
    if (!session.open(kLargeTxt, false)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  {
    PhaseScope phase("turn_10_pages");
    if (!turnTxtPages(*session.reader, 10)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.endScenario();
  return true;
}

#ifdef CROSSPOINT_EMULATED
bool runSleepWake10Cycles() {
  BENCHMARK.beginScenario("sleep_wake_10_cycles");
  BENCHMARK.noteScenarioMetadata("mode", "simulated");

  for (int i = 1; i <= kSleepWakeCycles; i++) {
    char phaseName[32];
    snprintf(phaseName, sizeof(phaseName), "wake_cycle_%02d", i);
    {
      PhaseScope phase(phaseName);
      char bootReadyMs[16];
      snprintf(bootReadyMs, sizeof(bootReadyMs), "%lu", millis());
      BENCHMARK.noteScenarioMetadata("boot_ready_ms", bootReadyMs);
      EpubSession session{*activeRenderer, *activeMappedInput};
      if (!session.open(kLargeTextEpub, false)) {
        LOG_ERR(MODULE, "Emulator sleep/wake cycle %d failed during open", i);
        BENCHMARK.endScenario();
        return false;
      }
      if (!session.reader->benchTurnPage(true)) {
        LOG_ERR(MODULE, "Emulator sleep/wake cycle %d failed during page turn", i);
        BENCHMARK.endScenario();
        return false;
      }
      delay(50);
    }
  }
  BENCHMARK.endScenario();
  return true;
}
#else
void enterBenchmarkDeepSleep(const uint8_t upcomingCycleNumber) {
  char phaseName[32];
  snprintf(phaseName, sizeof(phaseName), "enter_sleep_%02u", static_cast<unsigned int>(upcomingCycleNumber));
  {
    PhaseScope phase(phaseName);
    BENCHMARK.noteScenarioMetadata("sleep", "deep");
    drawStatusMessage(*activeRenderer, tr(STR_ENTERING_SLEEP), tr(STR_BENCHMARK_RESUMING), true);
    display.deepSleep();
  }
  BENCHMARK.endScenario();
  powerManager.startDeepSleep(*activeGpio);
}

bool continueSleepWake(const ResumeState& state) {
  if (strlen(state.runDir) == 0 && !BENCHMARK.isEnabled()) {
    return false;
  }
  if (!BENCHMARK.isEnabled() && !BENCHMARK.resumeRun(state.runDir)) {
    return false;
  }

  BENCHMARK.beginScenario("sleep_wake_10_cycles");
  char phaseName[32];
  snprintf(phaseName, sizeof(phaseName), "wake_cycle_%02d", state.cycleIndex + 1);
  {
    PhaseScope phase(phaseName);
    char bootReadyMs[16];
    snprintf(bootReadyMs, sizeof(bootReadyMs), "%lu", millis());
    BENCHMARK.noteScenarioMetadata("boot_ready_ms", bootReadyMs);
    EpubSession session{*activeRenderer, *activeMappedInput};
    if (!session.open(kLargeTextEpub, false) || !session.reader->benchTurnPage(true)) {
      BENCHMARK.endScenario();
      return false;
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "post-wake");
  BENCHMARK.endScenario();

  if (state.cycleIndex + 1 >= kSleepWakeCycles) {
    clearResumeState();
    return true;
  }

  ResumeState nextState = state;
  nextState.cycleIndex++;
  saveResumeState(nextState);
  enterBenchmarkDeepSleep(static_cast<uint8_t>(nextState.cycleIndex + 1));
  return false;
}

bool runSleepWake10Cycles() {
  ResumeState existingState;
  if (loadResumeState(existingState) && existingState.kind == static_cast<uint8_t>(ResumeKind::SleepWake)) {
    return continueSleepWake(existingState);
  }

  ResumeState state;
  state.kind = static_cast<uint8_t>(ResumeKind::SleepWake);
  state.cycleIndex = 0;
  fillRunDir(state, BENCHMARK.getRunDir());
  saveResumeState(state);

  BENCHMARK.beginScenario("sleep_wake_10_cycles");
  enterBenchmarkDeepSleep(1);
  return false;
}
#endif

bool runReadingDaySimulation() {
  BENCHMARK.beginScenario("reading_day_simulation");
  BENCHMARK.noteScenarioMetadata("mode", "compressed");

  EpubSession session{*activeRenderer, *activeMappedInput};
  {
    PhaseScope phase("cold_open");
    if (!session.open(kLargeTextEpub, true)) {
      BENCHMARK.endScenario();
      return false;
    }
  }

  for (int i = 1; i <= kReadingDayTurns; i++) {
    char phaseName[32];
    snprintf(phaseName, sizeof(phaseName), "reading_turn_%03d", i);
    {
      PhaseScope phase(phaseName);
      BENCHMARK.noteScenarioMetadata("kind", "reading_turn");
      if (!session.reader->benchTurnPage(true)) {
        BENCHMARK.endScenario();
        return false;
      }
    }
    if (i % 25 == 0) {
      char checkpoint[24];
      snprintf(checkpoint, sizeof(checkpoint), "day-turn-%03d", i);
      BENCHMARK.saveCheckpointScreenshot(*activeRenderer, checkpoint);
    }
    delay(25);
  }

  {
    PhaseScope phase("simulated_sleep");
    BENCHMARK.noteScenarioMetadata("sleep", "simulated");
    delay(100);
  }

  for (int i = 1; i <= kReadingDayExtraTurns; i++) {
    char phaseName[32];
    snprintf(phaseName, sizeof(phaseName), "post_sleep_turn_%02d", i);
    {
      PhaseScope phase(phaseName);
      BENCHMARK.noteScenarioMetadata("kind", "post_sleep_turn");
      if (!session.reader->benchTurnPage(true)) {
        BENCHMARK.endScenario();
        return false;
      }
    }
    delay(25);
  }

  FileBrowserActivity browser(*activeRenderer, *activeMappedInput, kLibraryRoot);
  browser.onEnter();
  {
    PhaseScope phase("library_browse");
    for (int i = 0; i < kReadingDayBrowseMoves; i++) {
      browser.benchMoveSelection(1);
      browser.benchRender();
    }
  }
  BENCHMARK.saveCheckpointScreenshot(*activeRenderer, "library-browse");
  browser.onExit();

  {
    PhaseScope phase("final_sleep_pause");
    BENCHMARK.noteScenarioMetadata("sleep", "simulated");
    delay(100);
  }

  BENCHMARK.endScenario();
  return true;
}

void finalizeRun() {
  BENCHMARK.endRun();
  drawStatusMessage(*activeRenderer, tr(STR_BENCHMARK_COMPLETE), BENCHMARK.getRunDir().c_str());
#ifdef CROSSPOINT_EMULATED
  delay(250);
  std::_Exit(0);
#endif
}

void runAllScenarios() {
  applyBenchmarkBaselineSettings();
  runtimeConfig = loadBenchmarkRuntimeConfig();

  if (!corpusExists()) {
    LOG_ERR(MODULE, "Benchmark corpus missing under %s", kCorpusRoot);
    drawStatusMessage(*activeRenderer, tr(STR_BENCHMARK_CORPUS_MISSING), kCorpusRoot);
    return;
  }

#ifndef CROSSPOINT_EMULATED
  ResumeState state;
  if (loadResumeState(state) && state.kind == static_cast<uint8_t>(ResumeKind::SleepWake) && strlen(state.runDir) > 0) {
    drawStatusMessage(*activeRenderer, tr(STR_BENCHMARK_RESUMING), state.runDir);
    if (!continueSleepWake(state)) {
      return;
    }
    if (shouldRunScenario(ScenarioReadingDaySimulation) &&
        !runScenario(&runReadingDaySimulation, "reading_day_simulation")) {
      return;
    }
    finalizeRun();
    return;
  }
#endif

  BENCHMARK.beginRun();
  drawStatusMessage(*activeRenderer, tr(STR_BENCHMARK_RUNNING), BENCHMARK.getRunDir().c_str());

  if (shouldRunScenario(ScenarioColdOpenLargeEpub) && !runScenario(&runColdOpenLargeEpub, "cold_open_large_epub")) {
    return;
  }
  if (shouldRunScenario(ScenarioWarmOpenLargeEpub) && !runScenario(&runWarmOpenLargeEpub, "warm_open_large_epub")) {
    return;
  }
  if (shouldRunScenario(ScenarioTurn20TextPages) && !runScenario(&runTurn20TextPages, "turn_20_text_pages")) {
    return;
  }
  if (shouldRunScenario(ScenarioTurn20ImageHeavyPages) &&
      !runScenario(&runTurn20ImageHeavyPages, "turn_20_image_heavy_pages")) {
    return;
  }
  if (shouldRunScenario(ScenarioChapterJumpForwardBack) &&
      !runScenario(&runChapterJumpForwardBack, "chapter_jump_forward_back")) {
    return;
  }
  if (shouldRunScenario(ScenarioNavigate100MenuMoves) &&
      !runScenario(&runNavigate100MenuMoves, "navigate_100_menu_moves")) {
    return;
  }
  if (shouldRunScenario(ScenarioSettingsChangeRoundtrip) &&
      !runScenario(&runSettingsChangeRoundtrip, "settings_change_roundtrip")) {
    return;
  }
  if (shouldRunScenario(ScenarioGhost50TurnsText) && !runScenario(&runGhost50TurnsText, "ghost_50_turns_text")) {
    return;
  }
  if (shouldRunScenario(ScenarioGhost50TurnsMixed) && !runScenario(&runGhost50TurnsMixed, "ghost_50_turns_mixed")) {
    return;
  }
  if (shouldRunScenario(ScenarioRepeatedPartialSameRegion) &&
      !runScenario(&runRepeatedPartialSameRegion, "repeated_partial_same_region")) {
    return;
  }
  if (shouldRunScenario(ScenarioWarmOpenLargeTxt) && !runScenario(&runTxtWarmOpen, "warm_open_large_txt")) {
    return;
  }

#ifdef CROSSPOINT_EMULATED
  if (shouldRunScenario(ScenarioSleepWake10Cycles) && !runScenario(&runSleepWake10Cycles, "sleep_wake_10_cycles")) {
    return;
  }
#else
  if (shouldRunScenario(ScenarioSleepWake10Cycles) && !runSleepWake10Cycles()) {
    return;
  }
#endif
  if (shouldRunScenario(ScenarioReadingDaySimulation) &&
      !runScenario(&runReadingDaySimulation, "reading_day_simulation")) {
    return;
  }
  finalizeRun();
}

}  // namespace

void begin(GfxRenderer& renderer, MappedInputManager& mappedInput, HalGPIO& gpio) {
  active = true;
  activeRenderer = &renderer;
  activeMappedInput = &mappedInput;
  activeGpio = &gpio;
  runAllScenarios();
}

void loop() {
  if (!active) {
    return;
  }
  delay(100);
}

bool isActive() { return active; }

#else

void begin([[maybe_unused]] GfxRenderer& renderer, [[maybe_unused]] MappedInputManager& mappedInput,
           [[maybe_unused]] HalGPIO& gpio) {}

void loop() {}

bool isActive() { return false; }

#endif

}  // namespace BenchmarkRunner
