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
- Current focus:
  - Hardware-only verification and any follow-up repair from device findings.
- Next files or flows to inspect:
  - `src/activities/reader/EpubReaderActivity.cpp` and `src/activities/reader/TxtReaderActivity.cpp` on device for bookmark/profile/stats behavior.
  - `src/activities/browser/OpdsBookBrowserActivity.cpp` on device for download collision handling and open-after-download flow.
  - `src/activities/reader/XtcReaderActivity.cpp` on device for portrait fast-path correctness and heap headroom.
- First follow-up questions to answer:
  - Is the whole-profile toggle understandable enough, or does the device UI need per-setting local controls?
  - Is the metadata-backed library surface sufficient, or is a full recursive SD metadata index still worth the cost?

## Resource Risks To Track

- EPUB parser and image conversion changes can affect cache invalidation and cold-open latency.
- Any added bookmark/profile state risks flash-write growth if not throttled.
- XTC optimization must justify any additional decode buffers against the 380 KB RAM ceiling.

## Stop Conditions

- Need a user decision or clarification.
- Local validation is blocked.
- Hardware-only testing is now the main remaining work.
- Before stopping, record the exact hardware verification step, benchmark result, or remaining on-device risk.
