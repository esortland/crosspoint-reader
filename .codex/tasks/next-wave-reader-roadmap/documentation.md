# Next Wave Reader Roadmap Status

Created: 2026-04-02
Slug: `next-wave-reader-roadmap`

## Current Status

- Phase: roadmap complete locally, including the post-device-feedback follow-up usability/performance wave
- Current milestone: local implementation and validation complete
- Next action: run the on-device verification checklist for the follow-up wave, with priority on EPUB stats responsiveness, per-book profile editing, OPDS cancel/open behavior, and full-library scanning on a real SD card.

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
- Device feedback confirmed that bookmarks and the new Library surface are working well, but also identified the remaining gaps this follow-up wave is targeting:
  - EPUB Reading Stats feels too slow.
  - Book Profile is only a toggle, not an editor.
  - File-browser delete exists but is undiscoverable.
  - The user wants a true full-library index rather than recents-backed Library.
- The follow-up wave intentionally stayed inside the existing memory model instead of adding a new global worker framework:
  - TXT buffer reuse uses one activity-lifetime 8 KB heap buffer instead of per-page `malloc/free`.
  - EPUB stats reuse cached section headers and fall back to a byte-based estimate for uncached spine items instead of forcing missing section builds.
  - The per-book profile editor reuses the existing reader-side settings snapshot and writes the same sidecar format, bumped to version 2 for the expanded fields.
  - Home recent-cover generation was moved out of the initial render path without adding a second background task.
  - OPDS async/cancel behavior uses one activity-owned worker task and downloader abort callbacks instead of redesigning the entire networking layer.
  - The new Library surface uses a persistent JSON cache plus incremental recursive scan, rather than a RAM-heavy all-at-once metadata crawl on startup.
  - The file-browser footer hint now surfaces both the existing Power-button search action and the long-press Open-to-delete action, instead of keeping either path hidden.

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

### 2026-04-02 - Follow-Up Usability/Performance Wave

- Local validation:
  - `clang-format -i lib/I18n/translations/english.yaml src/activities/ActivityResult.h src/activities/browser/OpdsBookBrowserActivity.cpp src/activities/browser/OpdsBookBrowserActivity.h src/activities/home/FileBrowserActivity.cpp src/activities/home/HomeActivity.cpp src/activities/home/RecentBooksActivity.cpp src/activities/home/RecentBooksActivity.h src/activities/reader/EpubReaderActivity.cpp src/activities/reader/EpubReaderActivity.h src/activities/reader/ReaderBookState.cpp src/activities/reader/ReaderBookState.h src/activities/reader/ReaderBookProfileSettingsActivity.cpp src/activities/reader/ReaderBookProfileSettingsActivity.h src/activities/reader/TxtReaderActivity.cpp src/activities/reader/TxtReaderActivity.h src/network/HttpDownloader.cpp src/network/HttpDownloader.h src/LibraryIndexStore.cpp src/LibraryIndexStore.h`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio run`
  - `PLATFORMIO_CORE_DIR=/tmp/crosspoint-pio-core ./.venv/bin/pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high`
- Validation results:
  - File-browser footer hint, TXT page-buffer reuse, EPUB stats estimation, per-book profile editor, Home cover scheduling, OPDS worker/cancel flow, downloader abort support, and the persistent full-library index all built together cleanly.
  - Final `pio run` passed after the browser-footer follow-up that also surfaced the search action.
  - Final `pio check` passed with `No defects found`.
  - Final build memory summary: `RAM 29.1% (95,228 / 327,680)`, `Flash 88.5% (5,801,451 / 6,553,600)`.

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
  - Follow-up wave: confirm the file browser shows the search hint for folders and the combined search/delete hint for files.
  - Follow-up wave: open EPUB Reading Stats on a partially cached large book and confirm the stats screen is near-instant instead of forcing a visible full reindex.
  - Follow-up wave: enable a book profile from inside EPUB/TXT, change settings in the in-book profile editor, reopen the same book, and confirm the local profile persists while global defaults remain intact for other books.
  - Follow-up wave: enter Home with missing recent-book covers and confirm the initial screen draws before missing covers finish generating.
  - Follow-up wave: start an OPDS feed load or book download, press Back, and confirm cancel works without hanging the activity; then complete a download and verify it opens the book.
  - Follow-up wave: open `Library`, let the recursive scan finish, and confirm it finds books that were never opened before and updates `/.crosspoint/library.json`.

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
  - Monitor free heap during the recursive library scan and the OPDS worker task to confirm the follow-up wave stays within the existing device headroom.
- Cache clear and re-parse if applicable:
  - Delete `.crosspoint/` after EPUB TOC, cover, or per-book persistence changes that may affect cache or derived data.

## Known Issues And Follow-Up

- Remaining risks:
  - Cover and thumbnail generation no longer stage source images, but they still depend on the existing converter heap profile; device verification should confirm there is no cold-open regression on large images.
  - EPUB Reading Stats is now fast because uncached chapters are estimated from known section densities and spine byte sizes; confirm on hardware that the estimate is acceptably close for large mixed-content books.
  - The per-book profile editor now exposes the snapshot-backed settings in-reader, but it still uses the global settings objects at runtime; device testing should confirm there is no confusing bleed-through after disabling a profile and reopening another book.
  - The library surface now performs a recursive SD scan and stores a persistent JSON index. Very large cards still need device verification for scan time and heap stability.
  - OPDS fetch/download is now worker-driven and cancelable. The task lifecycle is intentionally local to the activity and should be exercised on hardware for cancel/re-entry edge cases.
  - The XTC render optimization is intentionally portrait-only to keep the memory and correctness risk bounded; other orientations still use the older path.
