# Next Wave Reader Roadmap Spec

Created: 2026-04-02
Slug: `next-wave-reader-roadmap`

## Goal

- User-visible outcome:
  - Deliver the next reader-focused wave after `ux-perf-pack`: bookmarks, reading ETA, per-book reading profiles, better OPDS download UX, a metadata-backed library surface, and the remaining high-value performance work.
  - Order the work so shared storage and cache changes land before higher-level UI features depend on them.
  - Preserve device stability on ESP32-C3 while reducing avoidable SD-card I/O and synchronous settings writes.
  - Follow up on device findings with the next usability/performance wave: instant EPUB reading stats, an actual per-book profile editor, discoverable file-browser delete affordance, Home cover generation outside the render path, non-blocking OPDS with cancel, a real full-library index, and TXT page-buffer reuse.

## Non-Goals

- Explicitly out of scope:
  - Full highlight, annotation, or dictionary systems.
  - In-book search. It was implemented briefly during roadmap execution, then removed at user request.
  - Desktop simulation of the full firmware.
  - A broad networking redesign beyond OPDS download UX and downloader hot-path cleanup.
  - Large RAM-heavy full-book indexing approaches that violate the current memory budget.

## Constraints

- CrossPoint constraints that shape the implementation:
  - RAM ceiling is the primary constraint; avoid whole-book loads and repeated heap churn.
  - User-facing text must use `tr()`.
  - Reader and library UI must remain orientation-safe and respect logical button mapping.
  - Use existing HAL and `GUI` surfaces rather than SDK-direct shortcuts.
  - Cache or serialized-format changes must document invalidation and versioning impact.
- Performance or memory limits:
  - EPUB Reading Stats currently forces a full spine walk and may create missing section caches on demand:
    - `src/activities/reader/EpubReaderActivity.cpp:1141`
    - `src/activities/reader/EpubReaderActivity.cpp:1182`
  - Section cache files already persist `pageCount` in their header, so stats can avoid full page rebuilds if a lighter summary path is added:
    - `lib/Epub/Epub/Section.cpp:61`
    - `lib/Epub/Epub/Section.cpp:226`
  - Reader book profile state already stores orientation, font family/size, line spacing, paragraph alignment, extra spacing, screen margin, and hyphenation, but the reader menu only exposes a one-shot toggle:
    - `src/activities/reader/ReaderBookState.h:6`
    - `src/activities/reader/ReaderBookState.cpp:82`
    - `src/activities/reader/EpubReaderMenuActivity.cpp:29`
    - `src/activities/reader/TxtReaderMenuActivity.cpp:24`
  - File-browser delete and search actions are implemented but not surfaced in the footer UI:
    - `src/activities/home/FileBrowserActivity.cpp:150`
    - `src/activities/home/FileBrowserActivity.cpp:181`
    - `src/activities/home/FileBrowserActivity.cpp:313`
  - Home still generates missing recent-book covers from the activity render flow:
    - `src/activities/home/HomeActivity.cpp:53`
    - `src/activities/home/HomeActivity.cpp:247`
  - OPDS feed fetch and download still run synchronously on the activity loop, and downloads ignore input while active:
    - `src/activities/browser/OpdsBookBrowserActivity.cpp:79`
    - `src/activities/browser/OpdsBookBrowserActivity.cpp:230`
    - `src/activities/browser/OpdsBookBrowserActivity.cpp:309`
  - Library is still backed by `RECENT_BOOKS` rather than a full SD-card index:
    - `src/activities/home/RecentBooksActivity.cpp:18`
    - `src/RecentBooksStore.cpp:18`
  - TXT still allocates a new 8 KB chunk buffer on every page load:
    - `src/activities/reader/TxtReaderActivity.cpp:18`
    - `src/activities/reader/TxtReaderActivity.cpp:296`
  - Reader menu currently exposes chapter select, footnotes, rotation, auto-turn, percent jump, screenshot, QR, home, sync, and cache deletion, but not bookmarks or reading stats:
    - `src/activities/reader/EpubReaderMenuActivity.cpp:25`
  - Status bar currently only supports chapter page count, book percentage, and progress bar state:
    - `src/components/themes/BaseTheme.cpp:672`
  - Reader layout and orientation still read global settings directly:
    - `src/activities/reader/EpubReaderActivity.cpp:438`
    - `src/activities/reader/EpubReaderActivity.cpp:532`
    - `src/activities/reader/EpubReaderActivity.cpp:556`
    - `src/activities/reader/TxtReaderActivity.cpp:125`
  - File browser still sorts raw filenames from directory scans and uses keyboard search only within the current folder:
    - `src/activities/home/FileBrowserActivity.cpp:31`
    - `src/activities/home/FileBrowserActivity.cpp:91`
    - `src/activities/home/FileBrowserActivity.cpp:150`
  - Recent-book storage still only tracks path/title/author/cover path, which is not enough for a richer library surface:
    - `src/RecentBooksStore.h:5`
    - `src/RecentBooksStore.h:23`
  - OPDS download flow blocks input while downloading, chooses a root-level filename directly, and relies on downloader behavior that removes existing destinations before writing:
    - `src/activities/browser/OpdsBookBrowserActivity.cpp:94`
    - `src/activities/browser/OpdsBookBrowserActivity.cpp:324`
    - `src/network/HttpDownloader.cpp:146`
  - HTTP download progress still uses `std::function` in a utility path:
    - `src/network/HttpDownloader.h:13`
  - EPUB TOC parsing still stages `toc.ncx` and `toc.nav` temp files:
    - `lib/Epub/Epub.cpp:152`
    - `lib/Epub/Epub.cpp:209`
  - EPUB cover and thumb generation still stage temporary JPG/PNG files:
    - `lib/Epub/Epub.cpp:543`
    - `lib/Epub/Epub.cpp:630`
  - XTC grayscale rendering still re-decodes pixel values across multiple full-screen passes:
    - `src/activities/reader/XtcReaderActivity.cpp:227`
  - Settings and Wi-Fi credentials still save synchronously on mutation:
    - `src/CrossPointSettings.cpp:79`
    - `src/WifiCredentialStore.cpp:32`
    - `src/WifiCredentialStore.cpp:155`
- Review or delivery constraints:
  - This is a full-mode task because it spans reader UI, per-book persistence, EPUB caching, downloads, library surfaces, and XTC rendering.
  - Keep milestones small enough that each can be validated independently with `pio run` and targeted checks.
  - Record architecture shifts before changing persistent formats or cache layout.

## Deliverables

- Files, behaviors, or docs that must exist when complete:
  - Repo-local full roadmap docs with milestone order, evidence, validation, and handoff state.
  - An implementation sequence that covers all requested next-wave features and optimizations.
  - Clear milestone-specific validation commands and human-only smoke checks for device testing.

## Done When

- Acceptance checks:
  - All listed features and optimizations are assigned to explicit milestones with dependency order and rationale.
  - Each milestone has acceptance criteria, local validation commands, and human follow-up checks.
  - The first implementation action is recorded so execution can begin without re-planning.
  - The follow-up wave after initial device feedback is implemented locally and reflected in the roadmap status and validation log.
- Demo flow or smoke path:
  - Start from `ux-perf-pack` as the completed baseline.
  - Execute milestone order from shared I/O foundation to reader features, then library UX, then isolated performance polish.

## Initial Evidence

- Cite affected files with `path:line`.
  - `src/activities/reader/EpubReaderMenuActivity.cpp:25`
  - `src/components/themes/BaseTheme.cpp:672`
  - `src/activities/reader/EpubReaderActivity.cpp:438`
  - `src/activities/reader/EpubReaderActivity.cpp:532`
  - `src/activities/reader/EpubReaderActivity.cpp:556`
  - `src/activities/reader/TxtReaderActivity.cpp:125`
  - `src/activities/home/FileBrowserActivity.cpp:31`
  - `src/activities/home/FileBrowserActivity.cpp:150`
  - `src/RecentBooksStore.h:5`
  - `src/activities/browser/OpdsBookBrowserActivity.cpp:94`
  - `src/activities/browser/OpdsBookBrowserActivity.cpp:324`
  - `src/network/HttpDownloader.h:13`
  - `src/network/HttpDownloader.cpp:146`
  - `lib/Epub/Epub.cpp:152`
  - `lib/Epub/Epub.cpp:209`
  - `lib/Epub/Epub.cpp:543`
  - `lib/Epub/Epub.cpp:630`
  - `src/activities/reader/XtcReaderActivity.cpp:227`
  - `src/CrossPointSettings.cpp:79`
  - `src/WifiCredentialStore.cpp:32`
