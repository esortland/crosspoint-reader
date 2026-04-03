# Benchmark Harness Spec

Created: 2026-04-02
Slug: `benchmark-harness`

## Goal

- User-visible outcome:
  - Add a repeatable benchmark and optimization harness for CrossPoint/Xteink X4 that can prove before/after changes in page-turn speed, refresh behavior, ghosting-sensitive scenarios, and memory stability.
  - Provide a dedicated benchmark firmware mode for on-device measurements plus a fast local emulator-backed workflow for corpus generation, scripted scenario replay, screenshot comparison, and result diffing.
  - Keep the benchmark system lightweight enough to run on ESP32-C3 without destabilizing the normal firmware path.

## Non-Goals

- Explicitly out of scope:
  - Building or maintaining a second emulator implementation inside this repo. The fast local layer should use the external `Crosspoint-Emulator` project and treat `pluspoint-reader` as a reference for emulation plumbing patterns, not as a code import target.
  - Automatic analog ghosting truth on desktop. Hardware remains the source of truth for ghosting and battery.
  - PR policy plumbing. The user explicitly asked to disregard the PR-specific reporting policy.

## Constraints

- CrossPoint constraints that shape the implementation:
  - Build is Arduino/ESP32-C3 only today inside this repo; there is no native benchmark env in [platformio.ini:1](/Users/esort/Documents/projects/crosspoint-reader/platformio.ini#L1) through [platformio.ini:107](/Users/esort/Documents/projects/crosspoint-reader/platformio.ini#L107), so Layer A must target the external emulator repo rather than a new native env here.
  - The firmware is single-buffered on the display path via `-DEINK_DISPLAY_SINGLE_BUFFER_MODE=1` in [platformio.ini:22](/Users/esort/Documents/projects/crosspoint-reader/platformio.ini#L22) through [platformio.ini:39](/Users/esort/Documents/projects/crosspoint-reader/platformio.ini#L39), so benchmark-only memory additions must be justified carefully.
  - The current build version hook only injects branch info for the default env in [scripts/git_branch.py:57](/Users/esort/Documents/projects/crosspoint-reader/scripts/git_branch.py#L57) through [scripts/git_branch.py:69](/Users/esort/Documents/projects/crosspoint-reader/scripts/git_branch.py#L69); benchmark outputs need stronger build identifiers.
  - Storage access is centralized in `HalStorage` and `HalFile` in [lib/hal/HalStorage.h:13](/Users/esort/Documents/projects/crosspoint-reader/lib/hal/HalStorage.h#L13) through [lib/hal/HalStorage.h:95](/Users/esort/Documents/projects/crosspoint-reader/lib/hal/HalStorage.h#L95) and [lib/hal/HalStorage.cpp:21](/Users/esort/Documents/projects/crosspoint-reader/lib/hal/HalStorage.cpp#L21) through [lib/hal/HalStorage.cpp:159](/Users/esort/Documents/projects/crosspoint-reader/lib/hal/HalStorage.cpp#L159), making it the correct place for SD counters.
  - Display refresh selection goes through `HalDisplay` and the SSD1677 driver in [lib/hal/HalDisplay.cpp:36](/Users/esort/Documents/projects/crosspoint-reader/lib/hal/HalDisplay.cpp#L36) through [lib/hal/HalDisplay.cpp:58](/Users/esort/Documents/projects/crosspoint-reader/lib/hal/HalDisplay.cpp#L58) and [open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp:574](/Users/esort/Documents/projects/crosspoint-reader/open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp#L574) through [open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp:628](/Users/esort/Documents/projects/crosspoint-reader/open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp#L628).
  - Busy-wait timing is already isolated in [open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp:212](/Users/esort/Documents/projects/crosspoint-reader/open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp#L212) through [open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp:224](/Users/esort/Documents/projects/crosspoint-reader/open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp#L224).
  - Framebuffer screenshot saving already exists in [src/util/ScreenshotUtil.cpp:13](/Users/esort/Documents/projects/crosspoint-reader/src/util/ScreenshotUtil.cpp#L13) through [src/util/ScreenshotUtil.cpp:117](/Users/esort/Documents/projects/crosspoint-reader/src/util/ScreenshotUtil.cpp#L117), and the display driver already exposes a PBM save hook for non-Arduino builds in [open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp:686](/Users/esort/Documents/projects/crosspoint-reader/open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp#L686) through [open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp:733](/Users/esort/Documents/projects/crosspoint-reader/open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp#L733).
  - The main boot and sleep path lives in [src/main.cpp:231](/Users/esort/Documents/projects/crosspoint-reader/src/main.cpp#L231) through [src/main.cpp:416](/Users/esort/Documents/projects/crosspoint-reader/src/main.cpp#L416), including screenshot serial commands, idle sleep, and power-saving transitions.
  - The render path already has measurable boundaries:
    - `GfxRenderer::displayBuffer()` logs clear-to-display time in [lib/GfxRenderer/GfxRenderer.cpp:816](/Users/esort/Documents/projects/crosspoint-reader/lib/GfxRenderer/GfxRenderer.cpp#L816) through [lib/GfxRenderer/GfxRenderer.cpp:834](/Users/esort/Documents/projects/crosspoint-reader/lib/GfxRenderer/GfxRenderer.cpp#L834)
    - `ReaderUtils::displayWithRefreshCycle()` selects half vs fast refresh in [src/activities/reader/ReaderUtils.h:52](/Users/esort/Documents/projects/crosspoint-reader/src/activities/reader/ReaderUtils.h#L52) through [src/activities/reader/ReaderUtils.h:60](/Users/esort/Documents/projects/crosspoint-reader/src/activities/reader/ReaderUtils.h#L60)
    - EPUB render/index/display work is clustered in [src/activities/reader/EpubReaderActivity.cpp:557](/Users/esort/Documents/projects/crosspoint-reader/src/activities/reader/EpubReaderActivity.cpp#L557) through [src/activities/reader/EpubReaderActivity.cpp:952](/Users/esort/Documents/projects/crosspoint-reader/src/activities/reader/EpubReaderActivity.cpp#L952)
    - TXT render/display work is clustered in [src/activities/reader/TxtReaderActivity.cpp:506](/Users/esort/Documents/projects/crosspoint-reader/src/activities/reader/TxtReaderActivity.cpp#L506) through [src/activities/reader/TxtReaderActivity.cpp:530](/Users/esort/Documents/projects/crosspoint-reader/src/activities/reader/TxtReaderActivity.cpp#L530)
  - Activity rendering is task-driven in [src/activities/ActivityManager.cpp:16](/Users/esort/Documents/projects/crosspoint-reader/src/activities/ActivityManager.cpp#L16) through [src/activities/ActivityManager.cpp:50](/Users/esort/Documents/projects/crosspoint-reader/src/activities/ActivityManager.cpp#L50), so synthetic scenario driving through the full activity stack would be more fragile than low-level deterministic scenarios.
  - The external SDL emulator already runs CrossPoint `setup()` and `loop()` against a directory-backed SD card in `/tmp/Crosspoint-Emulator/sim/src/main_sim.cpp:13` through `/tmp/Crosspoint-Emulator/sim/src/main_sim.cpp:107`, making it the right Layer A host target.
  - `Crosspoint-Emulator` compiles CrossPoint sources directly with `CROSSPOINT_ROOT` and `CROSSPOINT_EMULATED=1` in `/tmp/Crosspoint-Emulator/CMakeLists.txt:7` through `/tmp/Crosspoint-Emulator/CMakeLists.txt:148`, so benchmark mode should stay portable under `CROSSPOINT_EMULATED`.
  - `pluspoint-reader` documents a semi-emulated `env:emulated` workflow in `/tmp/pluspoint-reader/README.md:34` through `/tmp/pluspoint-reader/README.md:66`; use it as a reference for workflow ideas, not as the primary benchmark runtime.

## Deliverables

- Files, behaviors, or docs that must exist when complete:
  - Repo-local full task docs for the benchmark harness.
  - A dedicated benchmark firmware environment and `BENCHMARK_MODE`.
  - Machine-readable CSV and JSONL outputs under `/bench/...` on SD.
  - Fixed corpus generation scripts and benchmark documentation.
  - Screenshot checkpoint support for benchmark runs.
  - A host-side comparison tool that compares two runs and flags regressions.

## Done When

- Acceptance checks:
  - Benchmark mode can run deterministically from a fixed corpus and write comparable outputs.
  - Core prioritized scenarios are runnable and produce metrics plus screenshot checkpoints.
  - Storage, display, and memory counters are captured per phase.
  - The comparison script can diff two runs and summarize latency, heap, refresh, and screenshot deltas.
  - Emulator setup/run instructions exist for Layer A, while explicitly marking Layer B device runs as the only source of truth for ghosting, wake latency, and battery.

## Initial Evidence

- Cite affected files with `path:line`.
  - [platformio.ini:1](/Users/esort/Documents/projects/crosspoint-reader/platformio.ini#L1)
  - [platformio.ini:50](/Users/esort/Documents/projects/crosspoint-reader/platformio.ini#L50)
  - [scripts/git_branch.py:57](/Users/esort/Documents/projects/crosspoint-reader/scripts/git_branch.py#L57)
  - [lib/hal/HalStorage.h:13](/Users/esort/Documents/projects/crosspoint-reader/lib/hal/HalStorage.h#L13)
  - [lib/hal/HalStorage.cpp:21](/Users/esort/Documents/projects/crosspoint-reader/lib/hal/HalStorage.cpp#L21)
  - [lib/hal/HalDisplay.cpp:36](/Users/esort/Documents/projects/crosspoint-reader/lib/hal/HalDisplay.cpp#L36)
  - [lib/GfxRenderer/GfxRenderer.cpp:816](/Users/esort/Documents/projects/crosspoint-reader/lib/GfxRenderer/GfxRenderer.cpp#L816)
  - [src/util/ScreenshotUtil.cpp:13](/Users/esort/Documents/projects/crosspoint-reader/src/util/ScreenshotUtil.cpp#L13)
  - [open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp:212](/Users/esort/Documents/projects/crosspoint-reader/open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp#L212)
  - [open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp:574](/Users/esort/Documents/projects/crosspoint-reader/open-x4-sdk/libs/display/EInkDisplay/src/EInkDisplay.cpp#L574)
  - [src/main.cpp:231](/Users/esort/Documents/projects/crosspoint-reader/src/main.cpp#L231)
  - [src/activities/reader/ReaderUtils.h:52](/Users/esort/Documents/projects/crosspoint-reader/src/activities/reader/ReaderUtils.h#L52)
  - [src/activities/reader/EpubReaderActivity.cpp:557](/Users/esort/Documents/projects/crosspoint-reader/src/activities/reader/EpubReaderActivity.cpp#L557)
  - [src/activities/reader/TxtReaderActivity.cpp:506](/Users/esort/Documents/projects/crosspoint-reader/src/activities/reader/TxtReaderActivity.cpp#L506)
  - `/tmp/Crosspoint-Emulator/CMakeLists.txt:7`
  - `/tmp/Crosspoint-Emulator/sim/src/main_sim.cpp:13`
  - `/tmp/pluspoint-reader/README.md:34`
