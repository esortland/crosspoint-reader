# Benchmarking CrossPoint

This repo now supports a 3-layer benchmark workflow:

1. Layer A: fast local loop through the external `Crosspoint-Emulator`.
2. Layer B: `env:benchmark` firmware on real Xteink X4 hardware.
3. Layer C: a short human visual pass for ghosting, flash annoyance, text crispness, and grayscale quality.

## Layer A: Emulator

Use the external SDL emulator for fast scenario replay and screenshot capture.

Requirements:
- A local checkout of `Crosspoint-Emulator`
- SDL2 and CMake installed on the host
- A prepared benchmark SD root containing `bench/corpus`

Prepare the benchmark corpus:

```sh
python3 scripts/generate_benchmark_corpus.py --sd-root /tmp/crosspoint-bench-sd --clean
```

Run the emulator benchmark:

```sh
python3 scripts/run_benchmark_emulator.py \
  --emulator-root /path/to/Crosspoint-Emulator \
  --sd-root /tmp/crosspoint-bench-sd
```

The helper configures `Crosspoint-Emulator` against this repo with `BENCHMARK_MODE=1`, stages a clean SD root from `<sd-root>/bench/corpus`, writes `/bench/config.txt` for the requested scenario selection, runs the benchmark harness, and copies the resulting run back under:

```text
<sd-root>/bench/runs/run-.../
```

If the emulator exits with a non-zero status, the helper now fails the run instead of silently reporting success. Any
persisted partial output still remains under `bench/runs` for inspection.

Defaults:
- `--scenario-set priority`
- `--timeout-sec 600`

Useful options:

```sh
# Run the smaller default priority pack
python3 scripts/run_benchmark_emulator.py \
  --emulator-root /path/to/Crosspoint-Emulator \
  --sd-root /tmp/crosspoint-bench-sd

# Run the full scenario pack
python3 scripts/run_benchmark_emulator.py \
  --emulator-root /path/to/Crosspoint-Emulator \
  --sd-root /tmp/crosspoint-bench-sd \
  --scenario-set full

# Run a single targeted scenario for a fast inner loop
python3 scripts/run_benchmark_emulator.py \
  --emulator-root /path/to/Crosspoint-Emulator \
  --sd-root /tmp/crosspoint-bench-sd \
  --scenario navigate_100_menu_moves
```

Each persisted run directory also includes the exact benchmark config used (`config.txt`) so before/after comparisons stay attributable.

Supported `/bench/config.txt` keys:
- `scenario_set=priority|full`
- repeated `scenario=<name>`

`scenario_set=priority` is environment-sensitive on purpose:
- Layer A emulator `priority`: the current stress-oriented inner-loop pack, including image-heavy and sleep/wake coverage.
- Layer B device `priority`: a safer default pack for real hardware smoke runs, currently:
  - `turn_20_text_pages`
  - `navigate_100_menu_moves`
  - `settings_change_roundtrip`
- Use `scenario_set=full` or explicit repeated `scenario=...` lines when you want the longer hardware run with
  image-heavy, ghosting, and sleep/wake scenarios.

Use Layer A for:
- parser/layout timing
- scripted page-turn and menu-navigation timing
- dirty-tile / dirty-rect comparisons
- screenshot regression checks

Do not use Layer A as the final truth for:
- ghosting quality
- wake latency on battery
- battery drain

Practical note:
- `turn_20_image_heavy_pages` is intentionally expensive with the current corpus and dominates wall-clock time in the priority and full packs.
- For quick per-commit work, prefer `--scenario <name>` against the subsystem you are actively changing.

## Layer B: Real Device

Build the dedicated benchmark firmware:

```sh
PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark
```

Flash it with either:

```sh
PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run -e benchmark -t upload
```

or the generated:

```text
.pio/build/benchmark/firmware.bin
```

Copy the benchmark corpus to the SD card root so the device sees:

```text
/bench/corpus/books/...
/bench/corpus/library/...
```

For the current device benchmark flow, `priority` is the recommended starting point because it avoids the reboot-heavy
sleep/wake scenario and the longer image/ghost stress passes unless you request them explicitly.

The benchmark build will take over boot automatically and write results under:

```text
/bench/runs/run-.../
```

Notes:
- `sleep_wake_10_cycles` uses persisted resume state on hardware because the X4 cannot auto-wake itself through battery deep sleep.
- `reading_day_simulation` is a compressed scripted workload for relative comparison, not a literal multi-hour drain test.

## Compare Runs

Compare run directories:

```sh
python3 scripts/compare_benchmark_runs.py /path/to/baseline-run /path/to/candidate-run
```

Compare screenshots directly:

```sh
python3 scripts/compare_benchmark_screens.py \
  /path/to/baseline-run/screenshots \
  /path/to/candidate-run/screenshots
```

## Human Review Checklist

Run this after any render or refresh-scheduling change:

- Does text still look crisp?
- Are partial refresh artifacts more visible?
- Is full-screen flashing more annoying?
- Do grayscale images or covers look worse?
- Does wake feel slower or less stable?
- Does the device still have comfortable free heap during long scenarios?
