# UX and performance improvement pack Runbook

Created: 2026-04-02
Slug: `ux-perf-pack`

## Operating Rules

- `plan.md` is the source of truth for milestone order.
- Keep diffs scoped to one milestone at a time.
- Run milestone validation immediately after each implementation step.
- Repair failures before moving on.
- Update `documentation.md` continuously.
- Record new resource risks before changing allocations, caches, tasks, ISR behavior, or storage writes.

## Execution Loop

1. Read the current milestone and evidence.
2. Make the smallest cohesive edit.
3. Run the milestone validation commands.
4. Repair failures.
5. Update `documentation.md`.
6. Continue or stop with a handoff note.

## Current Milestone Focus

- Completed:
  - Debounced progress persistence in EPUB/TXT/XTC.
  - Incremental recent-cover work in Home.
  - Recents metadata fallback.
  - EPUB chapter indexing streamed directly from zip with real progress.
  - TXT indexing progress and lower-call-count wrapping.
  - File-browser prefix search and per-folder cursor memory.
- Evidence anchors:
  - src/activities/reader/EpubReaderActivity.cpp:639
  - src/activities/reader/XtcReaderActivity.cpp:141
  - src/activities/reader/TxtReaderActivity.cpp:325
  - src/activities/home/HomeActivity.cpp:53
  - src/RecentBooksStore.cpp:70

## Stop Conditions

- Need a user decision or clarification.
- Local validation is blocked.
- Hardware-only testing is now the main remaining work.
