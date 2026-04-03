# Benchmark Harness Status

Created: 2026-04-02
Slug: `benchmark-harness`

## Current Status

- Phase: Stable harness maintenance and hardware validation
- Current milestone: Branch cleanup after removing adaptive/runtime tuning experiments
- Next action: validate the cleaned benchmark firmware on device with the safe `priority` pack, then keep future
  optimization work opt-in and isolated from the default renderer contract

## Decisions

### 2026-04-03 (branch cleanup / clean-slate pass)

- Narrowed the branch back to the stable benchmark harness plus safe device-run controls.
- Removed the adaptive/runtime tuning layer from the branch:
  - deleted `lib/AdaptiveRefreshScheduler/*`
  - deleted `src/RuntimeTuning.h`
  - deleted `src/activities/reader/ReaderRenderTuning.h`
  - removed adaptive refresh hooks from `lib/GfxRenderer/*`, reader render paths, `ActivityManager`, `main.cpp`, and
    benchmark config parsing
- Kept the benchmark harness itself intact:
  - benchmark firmware takeover in `src/main.cpp`
  - scenario runner and machine-readable output in `src/benchmark/BenchmarkRunner.cpp` and `lib/Benchmark/*`
  - safer split priority masks for emulator vs real device
  - device resume bug fix for `sleep_wake_10_cycles`
  - UI rollback to full-frame refresh submission on main list/settings surfaces
- Rationale:
  - device A/B data showed no strong win for the adaptive reader experiment
  - recent device feedback showed that broad refresh-policy changes are too easy to leak into stable UI/reader paths
  - the branch is easier to trust if the harness remains but optimization policy work is removed until it has stronger
    hardware evidence

### 2026-04-02

- Task created.
- Full scaffold chosen because the work spans build configuration, benchmarking infrastructure, storage, display, screenshot tooling, and hardware resume behavior.
- The current repo has host-side microbenchmarks and framebuffer export hooks, but no native CrossPoint app target in-tree:
  - `platformio.ini` only defines embedded envs.
  - `EInkDisplay::saveFrameBufferAsPBM()` already exists for non-Arduino builds.
- The external `Crosspoint-Emulator` repo already provides the correct Layer A host runtime:
  - `/tmp/Crosspoint-Emulator/CMakeLists.txt` compiles this repo with `CROSSPOINT_ROOT` and `CROSSPOINT_EMULATED=1`.
  - `/tmp/Crosspoint-Emulator/sim/src/main_sim.cpp` runs CrossPoint `setup()` and `loop()` against SDL and a directory-backed SD card.
- `pluspoint-reader` confirms emulation is valuable for DX, but remains a fork-specific reference rather than the primary runtime target.
- The hardware harness remains the source of truth for ghosting, wake latency, and battery, while Layer A will provide fast deterministic replay and screenshot comparison through the external emulator.
- Deterministic lower-level scenario execution is preferred over brittle synthetic input replay through the entire activity stack.

### 2026-04-02 (later)

- Milestone 1 foundation landed locally:
  - benchmark build env in `platformio.ini`
  - build id injection in `scripts/git_branch.py`
  - benchmark recorder in `lib/Benchmark/BenchmarkManager.*`
  - storage/display/framebuffer instrumentation in `lib/hal/HalStorage.cpp`, `lib/hal/HalDisplay.cpp`, `lib/GfxRenderer/GfxRenderer.cpp`, `open-x4-sdk/.../EInkDisplay.cpp`, and `src/activities/reader/ReaderUtils.h`
- Fresh `env:benchmark` builds required explicit local library manifests for deterministic dependency discovery:
  - `lib/Benchmark/library.json`
  - `lib/hal/library.json`
  - `lib/GfxRenderer/library.json`

### 2026-04-02 (emulator pass)

- Layer A is now wired through repo-owned emulator overrides applied by `scripts/run_benchmark_emulator.py`.
- Added benchmark-emulator compatibility overrides under `scripts/emulator_overrides/Crosspoint-Emulator/` for:
  - stale network stubs (`sim/src/http_downloader_stub.cpp`)
  - HAL shims (`sim/include/HalStorage.h`, `sim/include/HalGPIO.h`, `sim/include/HalPowerManager.h`,
    `sim/src/hal_power_manager_stub.cpp`, `sim/include/HalSystem.h`, `sim/src/hal_system_stub.cpp`)
  - host runtime shims (`sim/include/ArduinoStub.h`, `sim/include/HardwareSerial.h`, `sim/include/WString.h`,
    `sim/include/WiFi.h`, `sim/include/NetworkUdp.h`, `sim/include/SdFat.h`, `sim/include/esp_system.h`,
    `sim/include/esp_mac.h`, `sim/include/qrcode.h`, `sim/include/FreeRTOSStub.h`, `sim/src/freertos_stub.cpp`)
  - web stack bypass for the benchmark path (`sim/include/network/CrossPointWebServer.h`, and CMake excludes for
    `src/network/CrossPointWebServer.cpp` and `src/network/WebDAVHandler.cpp`)
  - external emulator CMake overlay (`scripts/emulator_overrides/Crosspoint-Emulator/CMakeLists.txt`) so current
    CrossPoint libraries and benchmark sources are compiled.
- Device firmware remains the truth path; the emulator work is specifically to unlock fast scripted replay and screenshot
  comparison without weakening device code.

### 2026-04-02 (emulator completion pass)

- The main Layer A correctness blocker was in the simulator storage layer, not the benchmark scenarios:
  - `FsFile::openFullPath()` in the external simulator treated missing `O_RDONLY` opens as `"wb"` creates.
  - That meant code paths like `removeDir("/.../sections")` created a zero-byte `sections` file instead of observing a missing directory.
  - The resulting bad cache state then prevented section-cache writes and caused `sleep_wake_10_cycles` to abort early.
- The fix now lives in the repo-owned override `scripts/emulator_overrides/Crosspoint-Emulator/sim/src/sim_storage.cpp`:
  - missing read-only opens now fail instead of creating files
  - `mkdir()` now rejects pre-existing non-directory paths
  - `ensureDirectoryExists()` and `openFileForWrite()` now fail explicitly when a parent path is not a directory
- `scripts/run_benchmark_emulator.py` now stages a clean SD root for every emulator run instead of benchmarking directly against a mutable source tree:
  - stable corpus comes from `--sd-root/bench/corpus`
  - clean stage defaults to a sibling `*-emulator-stage` directory
  - benchmark outputs are copied back into `--sd-root/bench/runs/<run-id>/`
  - the exact runtime selection is copied into each persisted run as `config.txt`
- Benchmark runtime configuration is now file-driven via `/bench/config.txt`, parsed in `src/benchmark/BenchmarkRunner.cpp`:
  - `scenario_set=priority|full`
  - optional repeated `scenario=<name>` lines for targeted replay
- The default emulator workflow now uses the priority pack for Layer A and keeps the full pack available for deliberate runs.
- Emulator exit now uses `std::_Exit(...)` after flushing benchmark outputs, which avoids non-actionable global-destructor failures during host shutdown.
- `ActivityManager` no longer asserts in its destructor when compiled for `CROSSPOINT_EMULATED`, removing a second emulator-only shutdown false positive.

### 2026-04-02 (post-P0 kickoff)

- Reused the existing `benchmark-harness` long-horizon task stack instead of creating a second optimization-only task tree.
- The harness is now treated as the baseline for the remaining roadmap after P0:
  - P1.1 adaptive refresh scheduler
  - P1.2 dirty-region UI rendering
  - P1.3 wake/sleep discipline
  - later tile-signature, pipeline split, caching, and experimental waveform work
- Current code evidence for Milestone 1:
  - readers still use a fixed fast-vs-half cadence in `src/activities/reader/ReaderUtils.h`
  - XTC still duplicates the same cadence locally in `src/activities/reader/XtcReaderActivity.cpp`
  - `GfxRenderer::displayBuffer()` is the narrowest shared hook before display submission
  - benchmark output already captures dirty tiles/rects, refresh mode, and busy wait
- Current code evidence for Milestone 2:
  - `FileBrowserActivity::render()` still clears and redraws the full surface on every selection move
  - theme `drawList()` helpers draw a full page rather than row-local updates
  - `EInkDisplay::displayWindow()` exists, but currently heap-allocates window buffers per call

### 2026-04-02 (adaptive refresh + windowed UI pass)

- Milestone 1 is now landed locally:
  - reader refresh selection no longer depends on the old fixed `pagesUntilFullRefresh` cadence in
    `src/activities/reader/ReaderUtils.h`
  - refresh choice is now centralized in `lib/AdaptiveRefreshScheduler/*` and called from
    `lib/GfxRenderer/GfxRenderer.cpp`
  - benchmark output now records adaptive refresh telemetry via `lib/Benchmark/BenchmarkManager.*`
- Milestone 2 is partially landed locally:
  - `lib/GfxRenderer/GfxRenderer.cpp` and `lib/hal/HalDisplay.*` now expose a logical windowed-update path
  - `src/activities/home/FileBrowserActivity.*`, `src/activities/home/RecentBooksActivity.*`, and
    `src/activities/settings/SettingsActivity.*` now use full themed redraw in RAM plus windowed panel refreshes for
    same-page cursor moves
- The previous heap-allocation caveat in `EInkDisplay::displayWindow()` is resolved:
  - `open-x4-sdk/libs/display/EInkDisplay/include/EInkDisplay.h` now provides a fixed 48-row scratch buffer
  - `open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp` now transfers windowed updates in bounded chunks
    instead of allocating `std::vector` buffers on each UI move
- Resource impact of the scratch-buffer change:
  - `default` DRAM moved to `31.9% (104572 / 327680)`
  - `benchmark` DRAM moved to `47.8% (156660 / 327680)`
  - the roughly `4.8 KB` increase is the deliberate tradeoff for removing repeated allocator churn from the new
    window-refresh hot path

### 2026-04-02 (sleep transition cleanup)

- Milestone 3 core cleanup is now landed locally:
  - `src/activities/ActivityManager.cpp` no longer routes `goToSleep()` through one more old-activity loop iteration
    before swapping to `SleepActivity`
  - `src/main.cpp` now holds the render mutex across the sleep-screen handoff, adaptive-refresh invalidation, and
    display-controller deep-sleep entry so queued render work cannot race the final sleep transition
  - `src/benchmark/BenchmarkRunner.cpp` now uses the display-controller deep-sleep path on device between
    `sleep_wake_10_cycles` boots instead of jumping straight to MCU deep sleep
- Benchmark effect of the device sleep-path alignment:
  - device `sleep_wake_10_cycles` runs now emit explicit `enter_sleep_XX` phases before each hardware deep sleep
  - those phases measure the benchmark status-render plus display power-down/deep-sleep preparation path instead of
    hiding it outside the recorded scenario
- Resource impact:
  - no new persistent buffers or heap allocations were added in this pass
  - the change is behavioral and synchronization-oriented only

### 2026-04-03 (Milestone 4 landing + Milestone 5 opt-ins)

- Milestone 4 is now landed locally:
  - content-sensitive reader render selection now lives in `src/RuntimeTuning.h`,
    `src/activities/reader/ReaderRenderTuning.h`, `src/activities/reader/EpubReaderActivity.cpp`, and
    `src/activities/reader/TxtReaderActivity.cpp`
  - the benchmark runtime config in `src/benchmark/BenchmarkRunner.cpp` now accepts:
    - `content_aware_rendering=0|1`
    - `text_first_fast_mode=0|1`
  - `scripts/run_benchmark_emulator.py` now accepts repeated `--config-line ...` arguments so Layer A can write those
    same config keys into staged `/bench/config.txt` files without manual SD edits
- Measured-workload/runtime refinements landed with bounded memory cost:
  - `lib/Epub/Epub/blocks/ImageBlock.cpp` now skips image decode/render work during the font-prewarm scan because the
    scan only exists to collect glyphs for `drawText()`
  - `lib/GfxRenderer/FontCacheManager.cpp` now retains a bounded prewarm scan buffer instead of `shrink_to_fit()` on
    every page, reducing allocator churn in the reader hot path
  - `lib/Epub/Epub/Section.*` now keeps one bounded section-local page-offset table in RAM, capped at
    `2048` offsets (`~8 KB`), so normal EPUB page turns stop rereading the section LUT from SD on every render
- Milestone 5 is partially enabled, not completed:
  - text-first fast mode is now an explicit runtime/benchmark toggle, not a default behavior
  - custom LUT / semi-full waveform work and temperature-aware refresh remain deferred because the repo currently does not
    provide enough safe waveform evidence to justify device-risky panel changes

### 2026-04-03 (Layer A validation + harness repair)

- The Layer A runner bug from the previous pass is fixed:
  - `lib/Benchmark/BenchmarkManager.cpp` had a CSV format/argument mismatch in `endPhase()`
  - the missing `%u` for `adaptive_partials_since_strong` shifted later variadic arguments and crashed emulator runs before
    any benchmark phase could flush
  - `scripts/run_benchmark_emulator.py` now fails on a non-zero emulator exit code instead of silently copying a partial
    run and reporting success
- Targeted Layer A comparisons now complete with valid CSV/JSONL outputs and screenshots:
  - `turn_20_text_pages` baseline: `/tmp/crosspoint-bench-sd/bench/runs/run-1003-emu-ff18138`
  - `turn_20_text_pages` candidate (`text_first_fast_mode=1`): `/tmp/crosspoint-bench-sd/bench/runs/run-1006-emu-ff18138`
  - `turn_20_image_heavy_pages` baseline: `/tmp/crosspoint-bench-sd/bench/runs/run-1008-emu-ff18138`
  - `turn_20_image_heavy_pages` candidate (`content_aware_rendering=1`):
    `/tmp/crosspoint-bench-sd/bench/runs/run-1007-emu-ff18138`
- Measured deltas from `scripts/compare_benchmark_runs.py`:
  - `text_first_fast_mode=1`
    - median text page turn: `7.0 ms -> 3.0 ms` (`-57.1%`)
    - p95 text page turn: `8.0 ms -> 4.0 ms` (`-50.0%`)
    - full refresh rate: unchanged (`0.0 / 100 turns`)
    - min free heap: unchanged (`6291456`)
    - screenshot diffs: zero RMS / zero changed pixels across initial, page 10, and page 20 checkpoints
  - `content_aware_rendering=1`
    - median image-heavy page turn: `11768.5 ms -> 11718.0 ms` (`-0.43%`)
    - min free heap: unchanged (`6291456`)
    - screenshot diffs: zero RMS / zero changed pixels across initial, page 10, and page 20 checkpoints
- Current interpretation:
  - `text_first_fast_mode` has meaningful Layer A signal and is the strongest current candidate for broader promotion
  - `content_aware_rendering` is functioning and safe in Layer A, but the measured win is too small to justify stronger
    claims without device validation

### 2026-04-03 (device benchmark safety pass)

- The device benchmark default is now intentionally safer than the emulator default:
  - emulator `priority` remains the stress-oriented Layer A pack
  - device `priority` now maps to:
    - `turn_20_text_pages`
    - `navigate_100_menu_moves`
    - `settings_change_roundtrip`
  - `full` still enables the longer image-heavy / ghost / sleep-wake workload on hardware
- Rationale:
  - benchmark firmware owns boot in `src/main.cpp`, so any scenario-triggered reset immediately looks like a loop to the
    user
  - the old device `priority` pack included `turn_20_image_heavy_pages`, `sleep_wake_10_cycles`, and
    `ghost_50_turns_text`, which is too aggressive as the first on-device validation pass
- The device sleep/wake resume bug is also fixed:
  - after resuming `sleep_wake_10_cycles`, the runner no longer unconditionally executes `reading_day_simulation`
  - `reading_day_simulation` only runs if it was explicitly selected

### 2026-04-03 (device UX regression rollback)

- Real-device feedback overruled the previous adaptive-refresh rollout:
  - main list/settings screens showed duplicate cursor artifacts after the same-page windowed update path landed
  - normal reading/navigation also showed noticeably more strong/full refresh behavior than pre-`ff18138`
- File-backed evidence for the regression:
  - `src/activities/home/FileBrowserActivity.cpp`, `src/activities/home/RecentBooksActivity.cpp`, and
    `src/activities/settings/SettingsActivity.cpp` were redrawing the full framebuffer in RAM and then submitting only a
    narrow `displayWindow(...)` region on cursor moves
  - `lib/GfxRenderer/GfxRenderer.cpp` had changed zero-argument `displayBuffer()` from its old explicit fast-refresh
    meaning into an adaptive auto-select path, which affected many existing callers outside the intended experiment
  - `src/activities/reader/ReaderUtils.h` and `src/activities/reader/XtcReaderActivity.cpp` had replaced the old
    explicit fast/periodic-half page-turn cadence with the adaptive scheduler
- The safe rollback that is now landed locally:
  - zero-argument `GfxRenderer::displayBuffer()` once again means explicit `FAST_REFRESH`
  - adaptive selection is quarantined behind the new `GfxRenderer::displayBufferAdaptive()` entry point and is no longer
    the default behavior of existing callers
  - `FileBrowserActivity`, `RecentBooksActivity`, and `SettingsActivity` no longer use windowed cursor refreshes and now
    go back to full-frame refresh submission
  - `ReaderUtils` and `XtcReaderActivity` now use the old explicit `FAST_REFRESH` plus periodic `HALF_REFRESH` cadence
  - `ActivityManager` now invalidates adaptive-refresh state when switching activities so future experiments cannot carry
    one screen's ghost counter into the next
- Interpretation:
  - adaptive refresh and dirty-window UI updates are still valid benchmark targets, but they are not production-safe
    defaults on the X4 today
  - future adaptive work should return as explicit opt-in behavior backed by device A/B evidence, not as a silent
    semantic change to shared rendering APIs

### 2026-04-03 (safe P1 adaptive/sleep pass)

- The next safe optimization slice is now landed locally without changing the default reader or UI contract:
  - `RuntimeTuning` adds `adaptiveRefreshReaderOnly`, default-off.
  - `GfxRenderer::displayBufferAdaptive(...)` now requires an explicit render domain and is blocked outside reader use.
  - `ReaderUtils::displayWithRefreshCycle(...)` is the only current caller of the adaptive path, so the experiment is
    scoped to full-page reader turns.
  - `AdaptiveRefreshScheduler` now has a reader-only planning mode that can only keep or weaken refresh relative to the
    baseline cycle; it never escalates stronger than baseline.
  - `ActivityManager` now coalesces pending render notifications and suppresses new render requests during the final
    sleep transition.
- File-backed evidence for the chosen guardrails:
  - `lib/AdaptiveRefreshScheduler/AdaptiveRefreshScheduler.cpp` already treated `ghostScore >= 160`,
    `densityDeltaPercent >= 45`, or `partialsSinceStrongRefresh >= strongRefreshInterval` as strong-refresh triggers.
  - The new experiment falls back earlier (`ghostScore >= 120`, `densityDeltaPercent >= 35`, or capped partial-count
    threshold) instead of letting the adaptive planner become more aggressive than the stable baseline.
  - The reader fallback path is additionally capped by the baseline cycle mode for the current turn, so it cannot
    introduce extra HALF/FULL refreshes when the old cycle would have stayed FAST.
- Measurable outputs added for this pass:
  - benchmark phase metadata now records `refresh_policy=refresh_cycle|adaptive_reader_only`
  - benchmark config parsing now accepts `adaptive_refresh_reader_only=0|1`
  - refresh fallback causes are emitted through the existing benchmark `refresh_reason` channel as
    `adaptive_reader_fallback_*`
- Validation:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
    - Result: `RAM 31.9% (104572 / 327680)`, `Flash 88.7% (5811989 / 6553600)`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
    - Result: `RAM 47.8% (156660 / 327680)`, `Flash 89.0% (5830591 / 6553600)`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check -e benchmark --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
- Remaining hardware-only follow-up for this pass:
  - flash `default` and confirm no UI behavior changed with the new renderer/domain plumbing present but disabled
  - flash `benchmark` with `/bench/config.txt` A/B pairs for:
    - baseline `turn_20_text_pages`
    - `turn_20_text_pages` with `adaptive_refresh_reader_only=1`
  - compare `refresh_reason`, page-turn latency, and screenshot/ghosting behavior before considering wider exposure

## Verification Log

### 2026-04-02

- Repo/host detection:
  - `uname -s` -> `Darwin`
  - `git branch --show-current` -> `master`
  - `git remote -v`
  - `git status --short`
- Evidence gathering:
  - `rg -n "BENCH|benchmark|simulator|emulator|native|screenshot|dirty|refresh|ghost|sleep|wake|Battery|busy|partial|full refresh|displayBuffer|updateWindow|CSV|jsonl" platformio.ini src lib open-x4-sdk docs test scripts`
  - targeted reads of:
    - `platformio.ini`
    - `scripts/git_branch.py`
    - `lib/hal/HalStorage.*`
    - `lib/hal/HalDisplay.*`
    - `lib/GfxRenderer/GfxRenderer.cpp`
    - `src/main.cpp`
    - `src/util/ScreenshotUtil.cpp`
    - `src/activities/reader/ReaderUtils.h`
    - `src/activities/reader/EpubReaderActivity.cpp`
    - `src/activities/reader/TxtReaderActivity.cpp`
    - `open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp`
- External emulator evidence:
  - `sed -n '1,220p' /tmp/Crosspoint-Emulator/README.md`
  - `sed -n '1,260p' /tmp/Crosspoint-Emulator/CMakeLists.txt`
  - `sed -n '1,240p' /tmp/Crosspoint-Emulator/sim/src/main_sim.cpp`
  - `sed -n '1,220p' /tmp/pluspoint-reader/README.md`
- Validation:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark -t clean`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check -e benchmark --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - `python3 scripts/generate_benchmark_corpus.py --sd-root /tmp/crosspoint-bench-sd --clean`
  - `python3 scripts/compare_benchmark_runs.py --help`
  - `python3 scripts/compare_benchmark_screens.py --help`
  - `python3 scripts/run_benchmark_emulator.py --help`

### 2026-04-02 (emulator compatibility loop)

- Confirmed benchmark firmware still builds locally after the emulator-aware runner changes:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
  - Result: `RAM 44.2% (144780 / 327680)`, `Flash 88.8% (5818961 / 6553600)`
- Confirmed benchmark static analysis passes:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check -e benchmark --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Result: `No defects found`
- Exercised the external emulator build repeatedly through:
  - `python3 scripts/run_benchmark_emulator.py --emulator-root /tmp/Crosspoint-Emulator --sd-root /tmp/crosspoint-bench-sd`
- Current emulator progress:
  - the host build now gets through benchmark plumbing, reader activities, settings activities, theme code, `main.cpp`,
    and most library compilation before failing deeper in the library stack
  - the emulator build is now in an incremental compatibility tail: each rerun exposes the next missing host shim or
    library include, fixes land in `scripts/emulator_overrides/Crosspoint-Emulator/`, and the build advances further
    without changing device behavior

### 2026-04-02 (completed local validation)

- Benchmark firmware build:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
  - Result: `RAM 45.0% (147356 / 327680)`, `Flash 88.8% (5819789 / 6553600)`
- Benchmark static analysis:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check -e benchmark --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Result: `No defects found`
- Emulator priority-pack run completed and persisted:
  - `python3 scripts/run_benchmark_emulator.py --emulator-root /tmp/Crosspoint-Emulator --sd-root /tmp/crosspoint-bench-sd`
  - Persisted run: `/tmp/crosspoint-bench-sd/bench/runs/run-1009-emu-4c6778d`
  - Persisted config: `scenario_set=priority`
  - Screenshots present for:
    - `turn_20_text_pages`
    - `turn_20_image_heavy_pages`
    - `navigate_100_menu_moves`
    - `ghost_50_turns_text`
  - Priority-pack completion evidence in `results.jsonl` includes:
    - image-heavy open at `13607 ms`
    - repeated image-heavy turns at roughly `11-12 s` per cold uncached turn for the current corpus
    - `sleep_wake_10_cycles` through `wake_cycle_10`
- Emulator targeted replay completed and persisted:
  - `python3 scripts/run_benchmark_emulator.py --emulator-root /tmp/Crosspoint-Emulator --sd-root /tmp/crosspoint-bench-sd --scenario navigate_100_menu_moves --timeout-sec 120`
  - Persisted run: `/tmp/crosspoint-bench-sd/bench/runs/run-1005-emu-4c6778d`
  - Persisted config:
    - `scenario_set=priority`

### 2026-04-03

- Device benchmark safety validation:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
  - Result: `RAM 47.8% (156660 / 327680)`, `Flash 89.0% (5832563 / 6553600)`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check -e benchmark --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Result: `No defects found`
- Targeted Layer A benchmark validation:
  - `python3 scripts/run_benchmark_emulator.py --emulator-root /tmp/Crosspoint-Emulator --sd-root /tmp/crosspoint-bench-sd --scenario turn_20_text_pages --timeout-sec 300`
  - `python3 scripts/run_benchmark_emulator.py --emulator-root /tmp/Crosspoint-Emulator --sd-root /tmp/crosspoint-bench-sd --scenario turn_20_text_pages --config-line text_first_fast_mode=1 --timeout-sec 300`
  - `python3 scripts/run_benchmark_emulator.py --emulator-root /tmp/Crosspoint-Emulator --sd-root /tmp/crosspoint-bench-sd --scenario turn_20_image_heavy_pages --timeout-sec 900`
  - `python3 scripts/run_benchmark_emulator.py --emulator-root /tmp/Crosspoint-Emulator --sd-root /tmp/crosspoint-bench-sd --scenario turn_20_image_heavy_pages --config-line content_aware_rendering=1 --timeout-sec 900`
  - `python3 scripts/compare_benchmark_runs.py /tmp/crosspoint-bench-sd/bench/runs/run-1003-emu-ff18138 /tmp/crosspoint-bench-sd/bench/runs/run-1006-emu-ff18138`
  - `python3 scripts/compare_benchmark_runs.py /tmp/crosspoint-bench-sd/bench/runs/run-1008-emu-ff18138 /tmp/crosspoint-bench-sd/bench/runs/run-1007-emu-ff18138`
  - `python3 scripts/compare_benchmark_screens.py /tmp/crosspoint-bench-sd/bench/runs/run-1003-emu-ff18138/screenshots /tmp/crosspoint-bench-sd/bench/runs/run-1006-emu-ff18138/screenshots`
  - `python3 scripts/compare_benchmark_screens.py /tmp/crosspoint-bench-sd/bench/runs/run-1008-emu-ff18138/screenshots /tmp/crosspoint-bench-sd/bench/runs/run-1007-emu-ff18138/screenshots`
- Benchmark firmware validation after the harness fix:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
  - Result: `RAM 47.8% (156660 / 327680)`, `Flash 89.0% (5832563 / 6553600)`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check -e benchmark --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Result: `No defects found`
    - `scenario=navigate_100_menu_moves`

### 2026-04-02 (post-P0 optimization validation)

- Adaptive refresh / dirty-region build validation:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - Result: `RAM 31.9% (104572 / 327680)`, `Flash 88.7% (5812153 / 6553600)`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
  - Result: `RAM 47.8% (156660 / 327680)`, `Flash 89.0% (5830273 / 6553600)`
- Latest static analysis target:
  - rerun `pio check` for both `default` and `benchmark` after the sleep-transition cleanup
  - result: `No defects found`

### 2026-04-02 (sleep cleanup validation)

- Default firmware build:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - Result: `RAM 31.9% (104572 / 327680)`, `Flash 88.7% (5812359 / 6553600)`
- Benchmark firmware build:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
  - Result: `RAM 47.8% (156660 / 327680)`, `Flash 89.0% (5830663 / 6553600)`
- Default static analysis:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Result: `No defects found`
- Benchmark static analysis:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check -e benchmark --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Result: `No defects found`

### 2026-04-03 (Milestone 4 landing validation)

- Default firmware build:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - Result: `RAM 31.9% (104572 / 327680)`, `Flash 88.7% (5813847 / 6553600)`
- Benchmark firmware build:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
  - Result: `RAM 47.8% (156660 / 327680)`, `Flash 89.0% (5832563 / 6553600)`
- Default static analysis:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Result: `No defects found`
- Benchmark static analysis:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check -e benchmark --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Result: `No defects found`
- Tooling validation:
  - `python3 scripts/run_benchmark_emulator.py --help`
  - Result: help output includes the new repeated `--config-line` option for staged `/bench/config.txt` overrides

## Human Verification

- Device smoke test:
  - Required once benchmark mode exists. Real display quality, ghosting, and battery claims must be verified on hardware.
- Emulator smoke test:
  - Required once the runner exists. Validate that the same corpus and scenario names produce benchmark outputs under the external SDL emulator before treating Layer A as part of the inner loop.
- Orientation checks:
  - Benchmark page-render scenarios should be rerun in the intended fixed benchmark orientation and any alternate supported benchmark orientations.
- Heap or stack checks:
  - Monitor free heap during benchmark mode startup and repeated scenario runs.
- Cache clear and re-parse if applicable:
  - Clear `.crosspoint` when validating cold-open scenarios.

## Known Issues And Follow-Up

- The original `BenchmarkManager.cpp` portability blocker is resolved:
  - largest-free-block now falls back cleanly under `CROSSPOINT_EMULATED`
  - run output includes an `environment` tag (`device` vs `emulator`)
  - benchmark runs can be resumed for sleep/wake scenarios via `resumeRun(...)`
- Main unresolved benchmark-runner design item on hardware:
  - sleep/wake benchmarks require persisted resume state because deep sleep resets the MCU on hardware.
- Main remaining practical gap:
  - hardware truth still has to be established for:
    - real panel busy timing
    - partial/full refresh counts on X4 hardware
    - ghosting/artifact quality versus the saved emulator screenshots
    - battery delta and sleep-drain behavior
- Layer A runtime caveat:
  - the priority pack is intentionally smaller than the full pack, but it is not “instant” because the current image-heavy corpus intentionally stresses section and image caching; use `--scenario <name>` for single-scenario inner-loop work when iterating on one subsystem.
- Post-P0 implementation caveat:
  - the remaining roadmap is still too large for one unbroken diff; continue milestone-by-milestone and preserve
    benchmark comparability after each step.
- Remaining open front after this pass:
  - Milestone 4 still needs a deliberate pass on:
    - reusing the adaptive tile-signature path for broader runtime diffing where it materially helps
    - content-sensitive text/image render-path decisions instead of a single generic panel path
    - any selective cache additions to justify SD-vs-compute tradeoffs under benchmark evidence
