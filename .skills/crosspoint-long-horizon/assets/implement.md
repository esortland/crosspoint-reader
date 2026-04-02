# {{TITLE}} Runbook

Created: {{DATE}}
Slug: `{{SLUG}}`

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

## Stop Conditions

- Need a user decision or clarification.
- Local validation is blocked.
- Hardware-only testing is now the main remaining work.
