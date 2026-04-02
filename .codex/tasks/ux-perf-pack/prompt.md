# UX and performance improvement pack Spec

Created: 2026-04-02
Slug: `ux-perf-pack`

## Goal

- User-visible outcome:
  - Improve reading responsiveness, home-screen responsiveness, indexing feedback, and large-library navigation.
  - Reduce unnecessary SD-card writes and duplicate EPUB temp-file I/O without violating the ESP32-C3 RAM ceiling.
  - Add local tests or benchmarks where practical to show the changes are real.

## Non-Goals

- Explicitly out of scope:
  - Re-architecting the entire EPUB image cache model away from cached image files.
  - Adding desktop simulation of the full firmware.
  - Changing binary cache formats unless unavoidable.

## Constraints

- CrossPoint constraints that shape the implementation:
  - RAM ceiling is the primary constraint; avoid loading full chapters into memory.
  - User-facing text must use `tr()`.
  - UI changes must remain orientation-safe and keep logical button behavior intact.
  - Storage writes should be reduced, not increased.
- Performance or memory limits:
  - Existing evidence shows render-time progress saves in EPUB/XTC/TXT:
    - src/activities/reader/EpubReaderActivity.cpp:639
    - src/activities/reader/EpubReaderActivity.cpp:679
    - src/activities/reader/XtcReaderActivity.cpp:141
    - src/activities/reader/XtcReaderActivity.cpp:325
    - src/activities/reader/TxtReaderActivity.cpp:325
    - src/activities/reader/TxtReaderActivity.cpp:395
  - Home recents currently generate thumbnails after first render in a blocking loop:
    - src/activities/home/HomeActivity.cpp:53
    - src/activities/home/HomeActivity.cpp:252
  - EPUB section creation currently writes temp HTML, then reparses it:
    - lib/Epub/Epub/Section.cpp:139
    - lib/Epub/Epub/Section.cpp:206
  - EPUB parser currently writes cached image files and delays 50 ms after close:
    - lib/Epub/Epub/parsers/ChapterHtmlSlimParser.cpp:314
  - Cover/thumb generation currently writes temp JPG/PNG files before converting:
    - lib/Epub/Epub.cpp:541
    - lib/Epub/Epub.cpp:628
  - TXT wrapping currently re-allocates and recomputes widths repeatedly:
    - src/activities/reader/TxtReaderActivity.cpp:216
- Review or delivery constraints:
  - Keep diffs milestone-scoped.
  - Run local validation after each milestone.
  - Leave explicit hardware follow-up for heap/orientation/cache checks.

## Deliverables

- Files, behaviors, or docs that must exist when complete:
  - Debounced reader progress persistence across EPUB, TXT, and XTC.
  - Non-blocking or incremental recent-cover generation on Home.
  - Better Recents fallback behavior when metadata is absent.
  - Improved file-browser navigation for large libraries.
  - EPUB indexing path with reduced temp-file overhead and visible progress feedback.
  - Local tests and/or benchmarks covering the changed logic where feasible.

## Done When

- Acceptance checks:
  - `pio run` passes.
  - `pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high` passes.
  - New local tests/benchmarks run successfully.
  - The changed code paths are documented in the task verification log.
- Demo flow or smoke path:
  - Enter Home with cold recents cache and verify UI remains responsive while thumbnails fill in.
  - Open an EPUB/TXT/XTC, turn pages, and confirm progress is preserved without saving every render.
  - Open an uncached EPUB and see real indexing progress.
  - Navigate a large directory using the improved browser controls.

## Initial Evidence

- Cite affected files with `path:line`.
  - src/activities/home/HomeActivity.cpp:53
  - src/RecentBooksStore.cpp:70
  - src/RecentBooksStore.cpp:156
  - src/activities/home/FileBrowserActivity.cpp:73
  - src/activities/reader/EpubReaderActivity.cpp:639
  - src/activities/reader/XtcReaderActivity.cpp:141
  - src/activities/reader/TxtReaderActivity.cpp:130
  - lib/Epub/Epub/Section.cpp:139
  - lib/Epub/Epub/parsers/ChapterHtmlSlimParser.cpp:1002
  - lib/Epub/Epub.cpp:541
  - lib/ZipFile/ZipFile.cpp:496
