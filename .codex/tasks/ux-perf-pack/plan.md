# UX and performance improvement pack Plan

Created: 2026-04-02
Slug: `ux-perf-pack`

## Milestones

### Milestone 1

- Goal:
  - Reduce unnecessary storage writes and Home/Recents blocking work.
- Acceptance criteria:
  - EPUB/TXT/XTC progress saves are debounced.
  - Home recent-cover generation is incremental/lazy instead of one blocking loop.
  - Recents fall back to filename/title retention instead of omission when metadata is missing.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`

### Milestone 2

- Goal:
  - Improve indexing UX and reduce EPUB temp-file overhead in the chapter parsing path.
- Acceptance criteria:
  - EPUB indexing exposes meaningful progress.
  - Chapter parsing no longer requires writing a temporary HTML file to SD.
  - The fixed 50 ms delay after cached image extraction is removed or reduced with a safer alternative.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `./test/run_hyphenation_eval.sh english`

### Milestone 3

- Goal:
  - Improve large-library navigation, optimize TXT wrapping hot paths, and add local proof.
- Acceptance criteria:
  - File browser supports faster navigation for large directories.
  - TXT wrapping/indexing code reduces repeated width recomputation.
  - New local tests and/or benchmarks demonstrate the changed logic.
- Validation commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - Task-specific test/benchmark commands to be added in `documentation.md`

## Decision Notes

- Record scope or architecture changes here.
  - Start with full scaffold because the work touches storage, rendering, reader activities, EPUB caching, and UI flows.
  - Prefer chunked stream refactors over RAM-heavy `readFileToMemory()` for chapter parsing.

## Architecture Notes

- Capture intended structure before implementation drifts.
  - Debounced progress should use activity-local dirty state and explicit flush points.
  - EPUB section parsing can consume ZIP output through a `Print` sink that feeds Expat incrementally.
  - Home recents should process at most one missing thumbnail generation unit per render/update cycle.
