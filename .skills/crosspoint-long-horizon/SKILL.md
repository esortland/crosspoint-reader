---
name: crosspoint-long-horizon
description: Coordinate long-running CrossPoint Reader work with low process overhead. Use when a CrossPoint task spans multiple milestones, needs resumable repo-local context, is likely to require a handoff, or touches risky firmware areas such as memory, caching, rendering, storage, input, background tasks, or binary formats. This skill adds a lean durable worklog by default, a full four-file stack for larger efforts, and a bootstrap script that keeps milestones, validations, evidence, and status aligned with the repository's embedded-system constraints.
---

# CrossPoint Long Horizon

## Overview

This skill adds durable task memory on top of the repo's baseline CrossPoint guide in `../../AGENTS.md` and `../SKILL.md`. Keep this skill focused on long-horizon execution; do not duplicate the full firmware policy unless the task needs a specific section.

## Choose The Smallest Scaffold

Use the lightest structure that still preserves context across loops.

### Lean Mode

Use lean mode by default.

- Best for one feature, bug fix, or refactor that still needs multiple edit and validation loops.
- Creates one `task.md` file with goal, evidence, milestones, runbook, validation, and handoff state.
- Maps the blog's `prompt.md`, `plan.md`, `implement.md`, and `documentation.md` into one durable file to reduce overhead.

### Full Mode

Use full mode only when the task is large enough to justify separate files.

- Use it when the work will likely span multiple sessions, needs repeated handoffs, or touches more than three subsystems.
- Escalate to it for cache or binary-format changes, new background tasks, risky rendering changes, storage changes, or architecture work where decision history matters.
- Creates `prompt.md`, `plan.md`, `implement.md`, and `documentation.md`.

If you are unsure, start lean and upgrade to full when the single file becomes hard to review.

## Bootstrap The Task Files

Create the task scaffold before editing code.

```bash
python3 .skills/crosspoint-long-horizon/scripts/init_task.py --slug <task-slug>
python3 .skills/crosspoint-long-horizon/scripts/init_task.py --slug <task-slug> --mode full
python3 .skills/crosspoint-long-horizon/scripts/init_task.py --slug <task-slug> --title "Human readable title"
```

Defaults:

- Root directory: `.codex/tasks/`
- Mode: `lean`
- Title: generated from the slug

Notes:

- Keep task state repo-local so it survives long runs and handoffs.
- Leave the files under `.codex/tasks/` if they are only working memory.
- Move the generated markdown to a tracked location only when the task docs are part of the deliverable or reviewer context.

## Fill Durable Memory Before Editing

Do not start code edits until the scaffold contains enough context to keep the run on rails.

Always record:

- User goal and explicit non-goals.
- File-backed evidence with `path:line` citations for the modules you expect to touch.
- CrossPoint constraints that could invalidate a naive implementation: RAM ceiling, stack size, heap fragmentation, cache invalidation, i18n, orientation, HAL use, button mapping, and flash-write frequency.
- Milestones small enough to complete in one plan-edit-validate-repair loop.
- Exact validation commands for each milestone.
- Human-only verification that cannot be completed locally.

Read `references/long-horizon-structure.md` if you need the rationale behind the lean vs full split.

## Run The Loop

Use the same loop throughout the task:

1. Refresh the current milestone and evidence.
2. Make the smallest cohesive code change that can satisfy that milestone.
3. Run the milestone validation immediately.
4. Repair failures before moving on.
5. Update the task markdown with status, decisions, and remaining risks.
6. Either continue to the next milestone or stop with a clean handoff note.

Non-negotiable rules:

- Keep diffs scoped to the current milestone.
- Do not silently change the plan. Record decision notes when direction changes.
- Do not postpone failing validation to the end of the task.
- Before stopping, write the exact next action so another run can resume without re-discovery.

## CrossPoint-Specific Guardrails

The repo already defines the product rules. This skill exists to make them stick over long runs.

- Re-read only the relevant sections of `../../AGENTS.md` or `../SKILL.md` for the subsystem you are touching.
- Before proposing or making a change, capture the concrete file and line evidence that justifies it.
- If you add or change heap allocation, cache structure, ISR behavior, background tasks, or storage writes, record the resource risk and the verification plan in the task file.
- For UI work, explicitly note orientation handling, logical button mapping, `tr()` requirements, and use of `GUI` and HAL wrappers.
- For cache or serialized-format changes, record required version bumps and manual `.crosspoint` invalidation checks.

## Validation Standard

Each milestone needs both local validation and explicit human follow-up.

Use the smallest command set that proves the milestone:

- `pio run` for compile confidence.
- `pio check` when static analysis matters.
- `find src -name "*.cpp" -o -name "*.h" | xargs clang-format -i` or a touched-file equivalent when formatting is needed.
- Additional task-specific smoke commands when the change adds scripts or docs.

Always leave a human checklist when applicable:

- Device smoke test on hardware.
- Orientation coverage in all four modes for UI or layout changes.
- Heap or stack monitoring if memory behavior changed.
- Cache clear and re-parse if EPUB parsing, layout, or cache formats changed.

## Handoff Standard

Before pausing or ending the run, update the task file with:

- Current milestone and completion state.
- Last successful validation and its exact command.
- Open blockers, failing checks, or unresolved risks.
- Next file to inspect or command to run.
- Human-only verification still pending.

## Resources

- `scripts/init_task.py`: bootstrap lean or full task scaffolds.
- `references/long-horizon-structure.md`: distilled structure from the long-horizon Codex blog post and how it maps to CrossPoint work.
- `assets/*.md`: task templates copied by the bootstrap script.
