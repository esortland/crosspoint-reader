# UX and performance improvement pack Status

Created: 2026-04-02
Slug: `ux-perf-pack`

## Current Status

- Phase: validation complete
- Current milestone: Final wrap-up
- Next action: hardware smoke test on device for reader/home/browser flows.

## Decisions

### 2026-04-02

- Task created.
- Full scaffold chosen because the change set spans storage, reader rendering, EPUB parsing/cache, and UI flows.
- Initial evidence captured in `prompt.md` and `plan.md`.
- Implemented reader progress debouncing for EPUB, TXT, and XTC with forced save on exit.
- Changed Home recents cover generation to incremental visible-cover work and added filename fallback titles in recents storage/load paths.
- Replaced EPUB chapter temp-HTML indexing with direct zip-stream parsing and byte-based popup progress.
- Added TXT indexing progress, a lower-call-count wrap strategy, and file-browser prefix search plus per-folder cursor memory.
- Added host-side verification for the debouncer and a TXT wrap microbenchmark.

## Verification Log

### 2026-04-02

- Baseline before edits:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run` passed.
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high` passed.
  - `./test/run_hyphenation_eval.sh english` passed.
- Final validation after edits:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run` passed.
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high` passed with `No defects found`.
  - `bash test/run_reader_progress_debouncer.sh` passed.
  - `bash test/run_txt_wrap_benchmark.sh` passed.
  - TXT wrap microbenchmark:
    - `legacy width calls: 9257600`
    - `optimized width calls: 270800`
    - `legacy time (us): 9051018`
    - `optimized time (us): 66291`

## How To Run Or Demo

- Commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - `bash test/run_reader_progress_debouncer.sh`
  - `bash test/run_txt_wrap_benchmark.sh`
- Quick smoke test:
  - Open Home with recent books present.
  - Open EPUB/TXT/XTC and turn multiple pages, then back out and reopen to confirm debounced progress still resumes correctly.
  - Open an uncached EPUB and observe the indexing popup advance instead of staying static.
  - Open a large TXT and confirm indexing progress advances and page turns still land on the same content.
  - In the file browser, move into folders, back out, and confirm previous selections are restored; press power to search within the current folder.

## Human Verification

- Device smoke test:
  - Confirm page-turn latency feels unchanged or better after save debouncing.
- Orientation checks:
  - Verify Home, browser, and reader behaviors in all four orientations if affected.
- Heap or stack checks:
  - Watch free heap during Home thumb generation and first-open EPUB indexing.
- Cache clear and re-parse if applicable:
  - Delete `.crosspoint/` and reopen a large EPUB after parser changes.

## Known Issues And Follow-Up

- Remaining risks:
  - EPUB chapter parsing no longer stages temp HTML, but cover/thumb BMP generation still uses temp source files; direct-from-zip image conversion remains a follow-up if more EPUB I/O reduction is needed.
  - File-browser prefix search is intentionally lightweight and currently activated from the power button rather than a dedicated on-screen affordance.
