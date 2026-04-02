# Next Wave Reader Roadmap Status

Created: 2026-04-02
Slug: `next-wave-reader-roadmap`

## Current Status

- Phase: Milestones 1-6 implemented locally
- Current milestone: roadmap implementation complete pending human device and SD-card verification
- Next action: run the hardware smoke checklist for EPUB, TXT, XTC, OPDS, and library flows, with special attention to heap headroom and profile/bookmark persistence.

## Decisions

### 2026-04-02

- Task created.
- Full scaffold chosen because the roadmap spans reader UI, per-book persistence, EPUB caching, networking, library surfaces, and XTC rendering.
- `.codex/tasks/ux-perf-pack/` is treated as the completed predecessor baseline.
- Milestone order intentionally starts with shared storage and I/O work before new reader and library features depend on those paths.
- Per-book state was split into its own milestone so bookmarks and profile overrides can share one persistence model instead of creating ad hoc files later.
- XTC render optimization and hot-path callback cleanup were pushed to the end because they are lower leverage than bookmarks, profiles, and library/download UX.
- Milestone 1 removed EPUB TOC temp staging by streaming `toc.ncx` and `toc.nav` directly into the parsers.
- Milestone 1 added `ZipEntryInput` so JPG and PNG cover converters can consume ZIP entries directly without creating `.cover.jpg` or `.cover.png` temp files.
- Milestone 1 coalesced JSON writes by skipping unchanged settings, state, KOReader, and Wi-Fi payloads before calling `Storage.writeFile(...)`.
- Milestone 2 introduced a versioned JSON sidecar under `/.crosspoint/reader_state/<cache-key>.json` so bookmarks and per-book profiles survive layout cache deletion.
- Milestone 3 added shared bookmark/profile surfaces for EPUB and TXT without changing the existing resume/progress contract.
- Milestone 4 surfaced rolling ETA in a reader stats screen.
- Milestone 5 hardened OPDS downloads with temp-file writes, collision-safe destination naming, and open-after-download behavior.
- Milestone 5 used the metadata already stored in `RecentBooksStore` to provide a library-oriented surface with title/author sorting and a larger retained set, instead of adding a full recursive SD index in this pass.
- Milestone 6 removed `std::function` from the downloader and XTC hot paths, then added a portrait-only XTC 2-bit fast path that reuses predecoded physical masks across grayscale passes.
- After the roadmap landed, in-book search was removed from EPUB and TXT at user request so reader menus now expose bookmarks, stats, and profiles without search entry points.

## Verification Log

### 2026-04-02

- Created the full roadmap scaffold with:
  - `python3 .skills/crosspoint-long-horizon/scripts/init_task.py --slug next-wave-reader-roadmap --mode full --title "Next Wave Reader Roadmap"`
- Milestone 1 local validation:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `clang-format -i lib/ZipFile/ZipFile.cpp lib/ZipFile/ZipFile.h lib/JpegToBmpConverter/JpegToBmpConverter.h lib/JpegToBmpConverter/JpegToBmpConverter.cpp lib/PngToBmpConverter/PngToBmpConverter.h lib/PngToBmpConverter/PngToBmpConverter.cpp lib/Epub/Epub.cpp src/JsonSettingsIO.cpp`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
- Validation results:
  - `pio run` passed after fixing two compile-time access-control regressions in the new ZIP/JPEG adapter path.
  - `pio check` passed with `No defects found`.
  - Last build memory summary: `RAM 29.1% (95,228 / 327,680)`, `Flash 87.9% (5,761,429 / 6,553,600)`.

### 2026-04-02 - Milestones 2-6

- Local validation:
  - `find lib src test -type f \( -name '*.cpp' -o -name '*.h' \) | xargs clang-format -i`
  - `git checkout -- lib/EpdFont/builtinFonts lib/Epub/Epub/hyphenation/generated lib/uzlib/src/defl_static.h lib/uzlib/src/uzlib.h`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - `bash test/run_reader_progress_debouncer.sh`
  - `bash test/run_txt_wrap_benchmark.sh`
  - `bash test/run_xtc_render_benchmark.sh`
- Validation results:
  - Final `pio run` passed after the milestone 2-6 integrations and the post-`cppcheck` cleanup.
  - Final `pio check` passed with `No defects found`.
  - Last build memory summary: `RAM 29.1% (95,228 / 327,680)`, `Flash 88.4% (5,790,881 / 6,553,600)`.
  - `ReaderProgressDebouncer tests passed`.
  - TXT wrap benchmark:
    - `legacy width calls: 9,257,600`
    - `optimized width calls: 270,800`
    - `legacy time (us): 9,001,024`
    - `optimized time (us): 66,412`
  - XTC 2-bit render benchmark:
    - `legacy time (us): 11,206`
    - `optimized time (us): 5,047`
    - `pixel histogram: [95811, 96309, 96069, 95811]`
    - `optimized checksum: 2061830672938096155`

### 2026-04-02 - Search Removal Follow-Up

- Local validation:
  - `clang-format -i src/activities/reader/EpubReaderMenuActivity.h src/activities/reader/EpubReaderMenuActivity.cpp src/activities/reader/TxtReaderMenuActivity.h src/activities/reader/TxtReaderMenuActivity.cpp src/activities/reader/EpubReaderActivity.h src/activities/reader/EpubReaderActivity.cpp src/activities/reader/TxtReaderActivity.h src/activities/reader/TxtReaderActivity.cpp`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
- Validation results:
  - Reader-side search entry points, helper methods, and search-only English i18n keys were removed cleanly.
  - Final `pio run` passed after the removal.
  - Final `pio check` passed with `No defects found`.
  - Post-removal build memory summary: `RAM 29.1% (95,228 / 327,680)`, `Flash 88.3% (5,787,207 / 6,553,600)`.

## How To Run Or Demo

- Commands:
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
  - `bash test/run_reader_progress_debouncer.sh`
  - `bash test/run_txt_wrap_benchmark.sh`
  - `bash test/run_xtc_render_benchmark.sh`
- Quick smoke test:
  - Milestone 1: clear `.crosspoint`, reopen EPUBs, and compare cold-open/home behavior.
  - Milestone 1: confirm no `toc.ncx`, `toc.nav`, `.cover.jpg`, or `.cover.png` temp files are created under a book cache while TOC parsing and cover/thumb generation run.
  - Milestone 1: toggle settings or revisit Wi-Fi / KOReader credential screens without changing values and confirm the corresponding JSON file timestamps do not change.
  - Milestone 2/3: add bookmarks and enable a per-book profile in EPUB/TXT, reopen the book, then verify `/.crosspoint/reader_state/<cache-key>.json` persists and survives book-cache deletion.
  - Milestone 4: confirm stats/ETA surfaces remain responsive on hardware after several manual page turns.
  - Milestone 5: browse/download via OPDS, verify collision-safe naming plus `.part` cleanup, and confirm the download opens directly into the book.
  - Milestone 5: open the `Library` surface from Home and confirm the sorted metadata list remains responsive with a larger recent-book set.
  - Milestone 6: compare XTC 2-bit page-turn/render feel in portrait and confirm non-portrait orientations still render correctly on the fallback path.

## Human Verification

- Device smoke test:
  - Exercise EPUB, TXT, XTC, Home, library/browser, and OPDS download flows on hardware.
  - Reopen an uncached EPUB with a cover image and verify TOC, cover BMP, and thumb BMP all still generate correctly.
- Orientation checks:
  - Verify EPUB/TXT bookmark and stats screens in portrait, inverted, landscape clockwise, and landscape counter-clockwise.
  - Verify the XTC portrait fast path and the non-portrait fallback paths both render correctly.
- Heap or stack checks:
  - Monitor free heap during Milestone 1 cold-open and cover/thumb generation to ensure the new ZIP-entry adapters do not regress headroom.
  - Monitor free heap during bookmark/profile writes, OPDS downloads, and XTC grayscale rendering.
- Cache clear and re-parse if applicable:
  - Delete `.crosspoint/` after EPUB TOC, cover, or per-book persistence changes that may affect cache or derived data.

## Known Issues And Follow-Up

- Remaining risks:
  - Cover and thumbnail generation no longer stage source images, but they still depend on the existing converter heap profile; device verification should confirm there is no cold-open regression on large images.
  - Per-book profiles currently toggle as a whole snapshot of selected reader settings; there is not yet a dedicated per-setting local editor.
  - The library surface is metadata-backed and sorted, but it is still driven by the expanded `RecentBooksStore` rather than a full recursive SD metadata index.
  - The XTC render optimization is intentionally portrait-only to keep the memory and correctness risk bounded; other orientations still use the older path.
