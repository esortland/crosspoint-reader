#!/usr/bin/env python3
"""Build and run CrossPoint benchmarks through the external SDL emulator."""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path


def run(cmd: list[str], cwd: Path) -> None:
    print("+", " ".join(cmd))
    subprocess.run(cmd, cwd=cwd, check=True)


def sync_sdcard(sd_root: Path, emulator_sdcard: Path) -> None:
    if emulator_sdcard.exists() or emulator_sdcard.is_symlink():
        if emulator_sdcard.is_symlink() or emulator_sdcard.is_file():
            emulator_sdcard.unlink()
        else:
            shutil.rmtree(emulator_sdcard)
    try:
        emulator_sdcard.symlink_to(sd_root, target_is_directory=True)
    except OSError:
        shutil.copytree(sd_root, emulator_sdcard)


def prepare_stage_sdcard(source_sd_root: Path, stage_sd_root: Path) -> None:
    corpus_root = source_sd_root / "bench" / "corpus"
    if not corpus_root.exists():
        raise SystemExit(f"Benchmark corpus missing under: {corpus_root}")

    if stage_sd_root.exists():
        shutil.rmtree(stage_sd_root)

    (stage_sd_root / "bench").mkdir(parents=True, exist_ok=True)
    shutil.copytree(corpus_root, stage_sd_root / "bench" / "corpus")


def write_benchmark_config(stage_sd_root: Path, scenario_set: str, scenarios: list[str]) -> None:
    config_lines = [f"scenario_set={scenario_set}"]
    config_lines.extend(f"scenario={name}" for name in scenarios)
    (stage_sd_root / "bench" / "config.txt").write_text("\n".join(config_lines) + "\n", encoding="utf-8")


def apply_emulator_overrides(crosspoint_root: Path, emulator_root: Path) -> None:
    override_root = crosspoint_root / "scripts" / "emulator_overrides" / emulator_root.name
    if not override_root.exists():
        return

    for source in sorted(p for p in override_root.rglob("*") if p.is_file()):
        relative = source.relative_to(override_root)
        destination = emulator_root / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, destination)


def newest_run(sd_root: Path) -> Path | None:
    runs_dir = sd_root / "bench" / "runs"
    if not runs_dir.exists():
        return None
    runs = sorted((p for p in runs_dir.iterdir() if p.is_dir()), key=lambda p: p.stat().st_mtime)
    return runs[-1] if runs else None


def persist_run(stage_sd_root: Path, output_sd_root: Path) -> Path | None:
    run_dir = newest_run(stage_sd_root)
    if run_dir is None:
        return None

    output_run_dir = output_sd_root / "bench" / "runs" / run_dir.name
    output_run_dir.parent.mkdir(parents=True, exist_ok=True)
    if output_run_dir.exists():
        shutil.rmtree(output_run_dir)
    shutil.copytree(run_dir, output_run_dir)
    config_path = stage_sd_root / "bench" / "config.txt"
    if config_path.exists():
        shutil.copy2(config_path, output_run_dir / "config.txt")
    return output_run_dir


def main() -> None:
    parser = argparse.ArgumentParser(description="Run the CrossPoint benchmark harness in Crosspoint-Emulator.")
    parser.add_argument("--emulator-root", type=Path, required=True, help="Path to Crosspoint-Emulator")
    parser.add_argument("--crosspoint-root", type=Path, default=Path(__file__).resolve().parents[1], help="Path to this CrossPoint repo")
    parser.add_argument("--sd-root", type=Path, required=True, help="Prepared SD root containing bench/corpus")
    parser.add_argument(
        "--stage-root",
        type=Path,
        help="Optional clean staging SD root for the emulator run; defaults to a sibling of --sd-root",
    )
    parser.add_argument("--build-dir", type=Path, help="Optional emulator build directory")
    parser.add_argument("--timeout-sec", type=int, default=600)
    parser.add_argument(
        "--scenario-set",
        choices=("priority", "full"),
        default="priority",
        help="Scenario pack written to /bench/config.txt inside the staged SD root",
    )
    parser.add_argument(
        "--scenario",
        action="append",
        default=[],
        help="Optional specific scenario name to enable; may be repeated. If supplied, these override the scenario set.",
    )
    parser.add_argument(
        "--show-window",
        action="store_true",
        help="Run the SDL emulator with a visible window instead of the default headless dummy-video mode",
    )
    args = parser.parse_args()

    emulator_root = args.emulator_root.resolve()
    crosspoint_root = args.crosspoint_root.resolve()
    sd_root = args.sd_root.resolve()
    stage_root = args.stage_root.resolve() if args.stage_root else sd_root.parent / f"{sd_root.name}-emulator-stage"
    build_dir = args.build_dir.resolve() if args.build_dir else emulator_root / "build-bench"
    emulator_sdcard = emulator_root / "sdcard"

    prepare_stage_sdcard(sd_root, stage_root)
    write_benchmark_config(stage_root, args.scenario_set, args.scenario)
    sync_sdcard(stage_root, emulator_sdcard)
    apply_emulator_overrides(crosspoint_root, emulator_root)
    build_dir.mkdir(parents=True, exist_ok=True)

    commit = (
        subprocess.check_output(["git", "rev-parse", "--short", "HEAD"], cwd=crosspoint_root, text=True).strip()
    )
    cxx_flags = f'-DBENCHMARK_MODE=1 -DCROSSPOINT_BUILD_ID=\\"emu-{commit}\\"'

    run(
        [
            "cmake",
            "..",
            f"-DCROSSPOINT_ROOT={crosspoint_root}",
            f"-DCMAKE_CXX_FLAGS={cxx_flags}",
        ],
        build_dir,
    )
    run(["cmake", "--build", "."], build_dir)

    exe = build_dir / "crosspoint_emulator"
    print(f"+ {exe}")
    env = os.environ.copy()
    if not args.show_window:
        env.setdefault("SDL_VIDEODRIVER", "dummy")
        env.setdefault("SDL_RENDER_DRIVER", "software")
    proc = subprocess.Popen([str(exe)], cwd=build_dir, env=env)
    try:
        proc.wait(timeout=args.timeout_sec)
    except subprocess.TimeoutExpired:
        proc.kill()
        raise SystemExit(f"Emulator benchmark timed out after {args.timeout_sec}s")

    run_dir = persist_run(stage_root, sd_root)
    if run_dir:
        print(f"Latest benchmark run: {run_dir}")
    else:
        print("No benchmark run directory found", file=sys.stderr)
        raise SystemExit(1)


if __name__ == "__main__":
    main()
