# Benchmark Harness Plan

Created: 2026-04-02
Slug: `benchmark-harness`

## Milestones

### Milestone 1

- Goal:
  - Replace the fixed reader refresh cadence with an adaptive refresh scheduler backed by lightweight runtime diff metrics.
- Acceptance criteria:
  - Reader refresh selection no longer depends on `pagesUntilFullRefresh`.
  - Runtime refresh decisions account for dirty-tile percentage, density delta, and partials since the last stronger refresh.
  - The scheduler exposes benchmark-visible telemetry without adding a full previous-frame buffer in normal builds.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check -e benchmark --fail-on-defect low --fail-on-defect medium --fail-on-defect high`

### Milestone 2

- Goal:
  - Land dirty-region UI rendering for the highest-traffic navigation surfaces without destabilizing orientation handling.
- Acceptance criteria:
  - At least the file browser and one shared list-based settings surface can update selection changes without a full-screen refresh.
  - Partial-window updates fall back safely when the dirty region is too large or not byte-aligned.
  - Benchmark scenarios show lower dirty area or faster UI navigation for the targeted surfaces.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
  - `python3 scripts/run_benchmark_emulator.py --help`

### Milestone 3

- Goal:
  - Tighten wake/sleep discipline around display work, including batching and cleaner post-operation sleep behavior.
- Acceptance criteria:
  - Display updates can be grouped into one explicit transaction boundary before sleep-sensitive flows.
  - Wake/sleep benchmark phases capture enough timing to compare post-operation wake-to-sleep behavior.
  - No redundant redraw loops remain in the targeted flows.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`

### Milestone 4

- Goal:
  - Add the medium-effort runtime primitives that support later quality/speed work: tile signatures, content-sensitive rendering paths, and selective caching.
- Acceptance criteria:
  - Runtime tile signatures are available without a full previous-frame buffer in normal builds.
  - Content-sensitive render path selection exists for text-heavy vs image-heavy surfaces where it measurably matters.
  - Any new caches are bounded and justified against heap and SD costs.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check -e benchmark --fail-on-defect low --fail-on-defect medium --fail-on-defect high`

### Milestone 5

- Goal:
  - Explore the advanced text-first and waveform work behind explicit guards so experiments stay measurable and reversible.
- Acceptance criteria:
  - Text-first fast mode and any custom LUT or temperature-aware behavior remain opt-in and benchmarkable.
  - Experimental paths do not become the default without benchmark evidence.
  - Hardware-only caveats stay documented.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark`

## Decision Notes

- The repo does not currently expose a native app env, but the external `Crosspoint-Emulator` project already runs this firmware code against SDL and a directory-backed SD card, so Layer A should target that project instead of adding a second runtime here.
- `pluspoint-reader` remains useful as a reference for emulation-supported workflows, but it should not be treated as the primary benchmark host because it is a separate fork with different HAL/stub choices.
- Device scenarios will favor deterministic lower-level rendering/storage flows over brittle synthetic activity/input replay.
- Any framebuffer diff buffer added for dirty-tile counting must be benchmark-build only.
- Sleep/wake, ghosting, and battery deltas must be labeled as device-truth metrics even when Layer A can simulate scenario flow.
- Layer A now defaults to a smaller priority pack through `/bench/config.txt`, while keeping the full scenario set and per-scenario replay available for slower deliberate runs and future optimization work.
- The post-P0 optimization program should reuse the benchmark harness task stack instead of starting a second parallel task tree.
- New runtime diffing for adaptive refresh must stay below the cost of a full 48 KB previous-frame buffer in normal builds; tile signatures and coarse density metrics are acceptable, a second full framebuffer is not.

## Architecture Notes

- Current reader refresh selection is still a fixed fast-vs-half cadence in `ReaderUtils::displayWithRefreshCycle()` and the equivalent XTC paths, so Milestone 1 should centralize refresh decisions instead of adding more ad hoc counters.
- Current UI redraws still call `renderer.clearScreen()` and redraw the whole surface on every selection move in `FileBrowserActivity::render()` and theme `drawList()` helpers, so Milestone 2 needs both a logical dirty-rect API and a bounded physical-window refresh path.
- `EInkDisplay::displayWindow()` already exists as an experimental path, but it currently heap-allocates window buffers per call; if Milestone 2 reuses it, buffer strategy must be tightened first.
