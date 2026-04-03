#!/usr/bin/env python3
"""Compare benchmark screenshot directories and emit simple diff scores."""

from __future__ import annotations

import argparse
import json
from pathlib import Path

try:
    from PIL import Image, ImageChops, ImageStat
except ImportError as exc:
    raise SystemExit("Pillow is required: pip install pillow") from exc


def screenshot_map(root: Path) -> dict[str, Path]:
    return {str(path.relative_to(root)): path for path in sorted(root.rglob("*.bmp"))}


def compare_pair(baseline: Path, candidate: Path, diff_dir: Path | None) -> dict[str, float | str]:
    base_img = Image.open(baseline).convert("L")
    cand_img = Image.open(candidate).convert("L")
    diff = ImageChops.difference(base_img, cand_img)
    stat = ImageStat.Stat(diff)
    rms = stat.rms[0]
    mean_abs = stat.mean[0]
    changed = sum(1 for px in diff.getdata() if px != 0)
    total = diff.size[0] * diff.size[1]
    changed_ratio = changed / total if total else 0.0

    record = {
        "rms": round(rms, 4),
        "mean_abs": round(mean_abs, 4),
        "changed_ratio": round(changed_ratio, 6),
    }
    if diff_dir is not None:
        diff_dir.mkdir(parents=True, exist_ok=True)
        diff_path = diff_dir / baseline.name
        diff.save(diff_path)
        record["diff_image"] = str(diff_path)
    return record


def main() -> None:
    parser = argparse.ArgumentParser(description="Compare two benchmark screenshot directories.")
    parser.add_argument("baseline", type=Path, help="Baseline screenshots directory")
    parser.add_argument("candidate", type=Path, help="Candidate screenshots directory")
    parser.add_argument("--diff-dir", type=Path, help="Optional directory for saved diff images")
    parser.add_argument("--output-json", type=Path, help="Optional JSON output path")
    args = parser.parse_args()

    baseline = args.baseline.resolve()
    candidate = args.candidate.resolve()
    base_map = screenshot_map(baseline)
    cand_map = screenshot_map(candidate)
    common = sorted(set(base_map) & set(cand_map))

    results = {}
    for rel in common:
        diff_dir = args.diff_dir / Path(rel).parent if args.diff_dir else None
        results[rel] = compare_pair(base_map[rel], cand_map[rel], diff_dir)

    summary = {
        "baseline": str(baseline),
        "candidate": str(candidate),
        "compared": len(common),
        "missing_in_candidate": sorted(set(base_map) - set(cand_map)),
        "missing_in_baseline": sorted(set(cand_map) - set(base_map)),
        "results": results,
    }

    if args.output_json:
        args.output_json.parent.mkdir(parents=True, exist_ok=True)
        args.output_json.write_text(json.dumps(summary, indent=2, sort_keys=True) + "\n", encoding="utf-8")

    print(f"Compared {len(common)} screenshot pair(s)")
    for rel, result in list(results.items())[:20]:
        print(
            f"{rel}: rms={result['rms']:.4f} mean_abs={result['mean_abs']:.4f} "
            f"changed_ratio={result['changed_ratio']:.6f}"
        )


if __name__ == "__main__":
    main()
