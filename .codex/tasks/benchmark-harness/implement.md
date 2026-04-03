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
  - The benchmark harness remains landed locally.
  - The adaptive/runtime tuning layer has been removed from the branch.
  - The branch is back to the stable explicit reader/UI refresh path plus the benchmark firmware and tooling.
- Current focus:
  - Keep the benchmark harness stable and deterministic.
  - Keep shared reader/UI rendering on the explicit pre-experiment refresh contract.
  - Use future optimization work only as isolated, opt-in experiments after stronger device evidence exists.
  - Device benchmark UX:
    - keep the default hardware `priority` pack short and non-rebooting
    - reserve sleep/wake and longer ghost/image stress for explicit `full` or repeated `scenario=...` configs
- Next files or flows to inspect:
  - `src/benchmark/BenchmarkRunner.cpp`
  - `lib/Benchmark/BenchmarkManager.cpp`
  - `docs/contributing/benchmarking.md`
  - latest device `/bench/runs/run-.../results.csv` from the safe `priority` pack

## Resource Risks To Track

- Benchmark-mode framebuffer diffing may require a 48 KB prior-frame buffer. Keep it benchmark-build only and avoid heap churn.
- CSV/JSONL output must stream to files; do not accumulate whole-run results in RAM.
- Screenshot checkpoints must not use the interactive screenshot path that flashes a border and delays for one second.
- Emulator portability must not pull device-only ESP-IDF headers into host builds; guard those includes and fall back gracefully for unsupported metrics such as largest free block or panel battery data.
- Do not reintroduce refresh-policy experiments into shared renderer APIs without explicit hardware-backed gating.

## Stop Conditions

- Need a user decision or clarification.
- Local validation is blocked.
- Hardware-only testing is now the main remaining work.
- Before stopping, record the exact hardware verification step or failing command.
