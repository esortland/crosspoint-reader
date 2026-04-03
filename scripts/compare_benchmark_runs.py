#!/usr/bin/env python3
"""Compare two CrossPoint benchmark run directories and flag regressions."""

from __future__ import annotations

import argparse
import csv
import json
import math
import statistics
from pathlib import Path


def read_rows(run_dir: Path) -> list[dict[str, str]]:
    with (run_dir / "results.csv").open("r", encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def durations(rows: list[dict[str, str]], scenario: str, prefix: str) -> list[float]:
    return [
        float(row["duration_ms"])
        for row in rows
        if row["scenario"] == scenario and row["phase"].startswith(prefix)
    ]


def single_duration(rows: list[dict[str, str]], scenario: str, phase: str) -> float | None:
    for row in rows:
        if row["scenario"] == scenario and row["phase"] == phase:
            return float(row["duration_ms"])
    return None


def pct_change(baseline: float | None, candidate: float | None) -> float | None:
    if baseline in (None, 0) or candidate is None:
        return None
    return (candidate - baseline) * 100.0 / baseline


def min_heap(rows: list[dict[str, str]]) -> int | None:
    values = [int(row["heap_min"]) for row in rows if row.get("heap_min")]
    return min(values) if values else None


def full_refresh_rate(rows: list[dict[str, str]], scenario: str, prefix: str) -> float | None:
    matching = [row for row in rows if row["scenario"] == scenario and row["phase"].startswith(prefix)]
    if not matching:
        return None
    total_full = sum(int(row["full_refreshes"]) for row in matching)
    return total_full * 100.0 / len(matching)


def battery_delta(rows: list[dict[str, str]]) -> int | None:
    if not rows:
        return None
    first = int(rows[0]["battery_before"])
    last = int(rows[-1]["battery_after"])
    return last - first


def summarize(rows: list[dict[str, str]]) -> dict[str, float | int | None]:
    text_turns = durations(rows, "turn_20_text_pages", "page_turn_")
    image_turns = durations(rows, "turn_20_image_heavy_pages", "page_turn_")
    menu_moves = durations(rows, "navigate_100_menu_moves", "menu_move_")

    def p95(values: list[float]) -> float | None:
        if not values:
            return None
        ordered = sorted(values)
        idx = min(len(ordered) - 1, math.ceil(len(ordered) * 0.95) - 1)
        return ordered[idx]

    return {
        "median_page_turn_ms": statistics.median(text_turns) if text_turns else None,
        "p95_page_turn_ms": p95(text_turns),
        "median_image_turn_ms": statistics.median(image_turns) if image_turns else None,
        "cold_open_ms": single_duration(rows, "cold_open_large_epub", "open_render"),
        "warm_open_ms": single_duration(rows, "warm_open_large_epub", "open_render"),
        "median_menu_move_ms": statistics.median(menu_moves) if menu_moves else None,
        "full_refreshes_per_100_text_turns": full_refresh_rate(rows, "turn_20_text_pages", "page_turn_"),
        "min_free_heap": min_heap(rows),
        "battery_delta": battery_delta(rows),
    }


def compare_runs(baseline_rows: list[dict[str, str]], candidate_rows: list[dict[str, str]]) -> dict[str, object]:
    baseline = summarize(baseline_rows)
    candidate = summarize(candidate_rows)
    deltas = {}
    for key, baseline_value in baseline.items():
        candidate_value = candidate.get(key)
        if isinstance(baseline_value, (int, float)) and isinstance(candidate_value, (int, float)):
            deltas[key] = {
                "baseline": baseline_value,
                "candidate": candidate_value,
                "delta": candidate_value - baseline_value,
                "delta_pct": pct_change(float(baseline_value), float(candidate_value)),
            }
        else:
            deltas[key] = {
                "baseline": baseline_value,
                "candidate": candidate_value,
                "delta": None,
                "delta_pct": None,
            }
    return {"baseline": baseline, "candidate": candidate, "deltas": deltas}


def main() -> None:
    parser = argparse.ArgumentParser(description="Compare two CrossPoint benchmark run directories.")
    parser.add_argument("baseline", type=Path, help="Baseline run directory containing results.csv")
    parser.add_argument("candidate", type=Path, help="Candidate run directory containing results.csv")
    parser.add_argument("--page-turn-regression-pct", type=float, default=5.0)
    parser.add_argument("--cold-open-regression-pct", type=float, default=5.0)
    parser.add_argument("--full-refresh-regression", type=float, default=2.0)
    parser.add_argument("--min-heap-regression-bytes", type=int, default=4096)
    parser.add_argument("--battery-regression", type=int, default=1)
    parser.add_argument("--output-json", type=Path)
    args = parser.parse_args()

    baseline_rows = read_rows(args.baseline.resolve())
    candidate_rows = read_rows(args.candidate.resolve())
    report = compare_runs(baseline_rows, candidate_rows)

    failures = []
    deltas = report["deltas"]

    median_turn_delta = deltas["median_page_turn_ms"]["delta_pct"]
    if median_turn_delta is not None and median_turn_delta > args.page_turn_regression_pct:
        failures.append("median_page_turn_ms")

    cold_open_delta = deltas["cold_open_ms"]["delta_pct"]
    if cold_open_delta is not None and cold_open_delta > args.cold_open_regression_pct:
        failures.append("cold_open_ms")

    full_refresh_delta = deltas["full_refreshes_per_100_text_turns"]["delta"]
    if full_refresh_delta is not None and full_refresh_delta > args.full_refresh_regression:
        failures.append("full_refreshes_per_100_text_turns")

    heap_delta = deltas["min_free_heap"]["delta"]
    if heap_delta is not None and heap_delta < -args.min_heap_regression_bytes:
        failures.append("min_free_heap")

    battery_delta = deltas["battery_delta"]["delta"]
    if battery_delta is not None and battery_delta < -args.battery_regression:
        failures.append("battery_delta")

    report["failures"] = failures
    report["pass"] = not failures
    report["screenshots"] = {
        "baseline": str((args.baseline / "screenshots").resolve()),
        "candidate": str((args.candidate / "screenshots").resolve()),
    }

    if args.output_json:
        args.output_json.parent.mkdir(parents=True, exist_ok=True)
        args.output_json.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")

    print(f"Pass: {report['pass']}")
    for key, value in report["deltas"].items():
        print(
            f"{key}: baseline={value['baseline']} candidate={value['candidate']} "
            f"delta={value['delta']} delta_pct={value['delta_pct']}"
        )
    if failures:
        print("Regressions:", ", ".join(failures))


if __name__ == "__main__":
    main()
