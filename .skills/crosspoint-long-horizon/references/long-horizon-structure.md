# Long-Horizon Structure

Source: [Run long horizon tasks with Codex](https://developers.openai.com/blog/run-long-horizon-tasks-with-codex)

## Core Idea

The blog's main claim is that long-horizon coding works when the agent keeps durable project memory outside the transient chat stream. The stable loop is:

1. Plan.
2. Edit code.
3. Run validation.
4. Observe results.
5. Repair failures.
6. Update docs and status.
7. Repeat.

The important part is not the exact filenames. The important part is that the task keeps a durable definition of:

- What is being built.
- What counts as done.
- Which milestone is current.
- Which validations passed or failed.
- Which decisions changed the plan.

## Blog Structure

The blog used four markdown files:

- `prompt.md`: goals, non-goals, constraints, deliverables, done-when.
- `plan.md`: milestones, acceptance criteria, validation commands, decision notes.
- `implement.md`: runbook for how the agent should behave while executing.
- `documentation.md`: status, decisions, verification history, known issues, and follow-up.

This structure is ideal when the work is large enough that different readers need different views.

## CrossPoint Adaptation

CrossPoint already has a large project guide in `AGENTS.md` and `.skills/SKILL.md`, so blindly copying the four-file stack into every task adds overhead without much value.

Use this skill's two modes:

### Lean Mode

Collapse the four-file stack into one `task.md` when:

- The task can still be reviewed in one markdown file.
- The main risk is implementation drift, not project management complexity.
- The work is likely one PR, one branch, or one concentrated run with a possible handoff.

Lean mode keeps the same information, just not the same number of files.

### Full Mode

Split into `prompt.md`, `plan.md`, `implement.md`, and `documentation.md` when:

- The task is cross-cutting or architectural.
- The milestone list is long enough to bury status updates.
- Multiple runs or people will need to resume from the docs.
- You expect decision churn and need a clearer audit trail.

## What Must Exist In Either Mode

Regardless of mode, the task memory must contain:

- File-backed evidence with `path:line` citations.
- CrossPoint-specific constraints and risks.
- Milestones with acceptance criteria.
- Exact validation commands.
- Stop-and-fix behavior when validation fails.
- A current status and next step for handoff.

## CrossPoint-Specific Risks To Call Out

When the task touches these areas, mention them explicitly in the durable memory:

- RAM, stack usage, and heap fragmentation.
- Cache files or binary format versions.
- Background tasks or ISR interactions.
- Storage writes and write frequency.
- Orientation-specific UI behavior.
- `tr()` usage for user-facing strings.
- HAL wrappers instead of direct SDK calls.

## Default Task Root

The bootstrap script defaults to `.codex/tasks/` so the task state stays inside the repository without mixing with firmware source files. Move the files elsewhere only when review or versioning requires it.
