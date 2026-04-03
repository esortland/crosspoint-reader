# Benchmark Harness Runbook

Created: 2026-04-02
Slug: `benchmark-harness`

## Operating Rules

- `plan.md` is the source of truth for milestone order.
- Keep diffs scoped to one milestone at a time.
- Run milestone validation immediately after each implementation step.
- Repair failures before moving on.
- Update `documentation.md` continuously.
- Record benchmark-only RAM cost whenever new buffers or persistent state are introduced.

## Execution Loop

1. Refresh the current milestone and evidence.
2. Make the smallest cohesive edit.
3. Run the milestone validation commands.
4. Repair failures.
5. Update `documentation.md`.
6. Continue or stop with a handoff note.

## Current Milestone Focus

- Status:
  - Original benchmark-harness milestones are landed locally.
  - Post-P0 optimization work starts here, using this same task stack.
- Current focus:
  - Milestone 4:
    - decide which medium-effort runtime primitive gives the next best measured gain without spending another large
      RAM chunk
    - prefer work that reuses the now-landed adaptive tile signatures and benchmark telemetry before adding new caches
    - keep reader text/image split points measurable in both `default` and `benchmark` envs
- Next files or flows to inspect:
  - `lib/AdaptiveRefreshScheduler/AdaptiveRefreshScheduler.cpp`
  - `lib/GfxRenderer/GfxRenderer.cpp`
  - `src/activities/reader/EpubReaderActivity.cpp`
  - `src/activities/reader/TxtReaderActivity.cpp`
  - `src/activities/reader/XtcReaderActivity.cpp`
  - `lib/Epub/Epub/Section.cpp`
  - `src/benchmark/BenchmarkRunner.cpp`

## Resource Risks To Track

- Benchmark-mode framebuffer diffing may require a 48 KB prior-frame buffer. Keep it benchmark-build only and avoid heap churn.
- CSV/JSONL output must stream to files; do not accumulate whole-run results in RAM.
- Screenshot checkpoints must not use the interactive screenshot path that flashes a border and delays for one second.
- Emulator portability must not pull device-only ESP-IDF headers into host builds; guard those includes and fall back gracefully for unsupported metrics such as largest free block or panel battery data.
- Runtime adaptive refresh must not allocate a second full 48 KB framebuffer in normal builds.
- Any dirty-window implementation must not heap-allocate per selection move in tight UI loops.

## Stop Conditions

- Need a user decision or clarification.
- Local validation is blocked.
- Hardware-only testing is now the main remaining work.
- Before stopping, record the exact hardware verification step or failing command.
