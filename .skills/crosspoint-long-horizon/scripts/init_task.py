#!/usr/bin/env python3
"""Bootstrap low-overhead long-horizon task files for CrossPoint work."""

from __future__ import annotations

import argparse
import re
import sys
from datetime import date
from pathlib import Path

TEMPLATES = {
    "lean": {
        "lean-task.md": "task.md",
    },
    "full": {
        "prompt.md": "prompt.md",
        "plan.md": "plan.md",
        "implement.md": "implement.md",
        "documentation.md": "documentation.md",
    },
}


def normalize_slug(raw: str) -> str:
    slug = raw.strip().lower()
    slug = re.sub(r"[^a-z0-9]+", "-", slug)
    slug = re.sub(r"-{2,}", "-", slug).strip("-")
    if not slug:
        raise ValueError("slug must contain at least one letter or digit")
    return slug


def title_from_slug(slug: str) -> str:
    return " ".join(part.capitalize() for part in slug.split("-"))


def render_template(template_text: str, slug: str, title: str, today: str) -> str:
    return (
        template_text.replace("{{SLUG}}", slug)
        .replace("{{TITLE}}", title)
        .replace("{{DATE}}", today)
    )


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Create lean or full durable task files for CrossPoint long-horizon work.",
    )
    parser.add_argument("--slug", required=True, help="Task slug in words or hyphen-case.")
    parser.add_argument(
        "--title",
        help="Human-readable title. Defaults to a title-cased version of the slug.",
    )
    parser.add_argument(
        "--mode",
        choices=("lean", "full"),
        default="lean",
        help="Task scaffold mode. Defaults to lean.",
    )
    parser.add_argument(
        "--root",
        default=".codex/tasks",
        help="Directory where task folders are created. Defaults to .codex/tasks.",
    )
    parser.add_argument(
        "--force",
        action="store_true",
        help="Overwrite existing scaffold files in the target task directory.",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    try:
        slug = normalize_slug(args.slug)
    except ValueError as exc:
        print(f"[ERROR] {exc}")
        return 1

    title = args.title.strip() if args.title else title_from_slug(slug)
    today = date.today().isoformat()

    script_dir = Path(__file__).resolve().parent
    skill_dir = script_dir.parent
    assets_dir = skill_dir / "assets"

    root_dir = Path(args.root).expanduser()
    if not root_dir.is_absolute():
        root_dir = (Path.cwd() / root_dir).resolve()
    else:
        root_dir = root_dir.resolve()

    task_dir = root_dir / slug
    task_dir.mkdir(parents=True, exist_ok=True)

    created_files: list[Path] = []
    for source_name, target_name in TEMPLATES[args.mode].items():
        template_path = assets_dir / source_name
        if not template_path.exists():
            print(f"[ERROR] Missing template: {template_path}")
            return 1

        target_path = task_dir / target_name
        if target_path.exists() and not args.force:
            print(f"[ERROR] File already exists: {target_path}")
            print("        Re-run with --force to overwrite the scaffold.")
            return 1

        rendered = render_template(template_path.read_text(), slug, title, today)
        target_path.write_text(rendered)
        created_files.append(target_path)

    print(f"[OK] Created {args.mode} task scaffold at {task_dir}")
    for created_file in created_files:
        print(f"[OK] {created_file}")

    print("[NEXT] Fill the evidence, constraints, milestones, and validation sections before editing code.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
