# Next Wave Reader Roadmap Runbook

Created: 2026-04-02
Slug: `next-wave-reader-roadmap`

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

- Status:
  - Milestones 1-6 are implemented locally and validated with `pio run`, `pio check`, and the current host-side tests/benchmarks.
  - The follow-up usability/performance wave is also implemented locally and validated.
- Current focus:
  - Hardware verification of the follow-up wave:
    - file-browser delete hint discoverability
    - TXT page-turn stability after buffer reuse
    - instant-feeling EPUB stats on partially cached books
    - in-reader per-book profile editing and persistence
    - Home first paint before deferred cover generation
    - OPDS fetch/download cancel and open-after-download behavior
    - full-library SD scan/index stability and scan time
- Next files or flows to inspect:
  - On-device EPUB/TXT reader flows with `src/activities/reader/EpubReaderActivity.cpp`, `src/activities/reader/TxtReaderActivity.cpp`, and `src/activities/reader/ReaderBookProfileSettingsActivity.cpp`.
  - Home/library/browser flows with `src/activities/home/HomeActivity.cpp`, `src/activities/home/FileBrowserActivity.cpp`, `src/activities/home/RecentBooksActivity.cpp`, and `src/LibraryIndexStore.cpp`.
  - OPDS networking flows with `src/activities/browser/OpdsBookBrowserActivity.cpp` and `src/network/HttpDownloader.cpp`.
- First follow-up questions to answer:
  - Does the EPUB stats estimation stay acceptably accurate on image-heavy or lightly cached books?
  - Is recursive library scan time and memory acceptable on the user’s actual SD-card size?

## Resource Risks To Track

- EPUB parser and image conversion changes can affect cache invalidation and cold-open latency.
- Any added bookmark/profile state risks flash-write growth if not throttled.
- XTC optimization must justify any additional decode buffers against the 380 KB RAM ceiling.

## Stop Conditions

- Need a user decision or clarification.
- Local validation is blocked.
- Hardware-only testing is now the main remaining work.
- Before stopping, record the exact hardware verification step, benchmark result, or remaining on-device risk.
