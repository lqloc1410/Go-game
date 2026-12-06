#!/usr/bin/env python3
# AI-assisted: see AI170
"""Build and run differential core-logic tests comparing Board vs BoardReference."""

import argparse
import difflib
import subprocess
import sys
from pathlib import Path


SCRIPTS_DIR = Path(__file__).resolve().parent
TEST_ROOT = SCRIPTS_DIR.parent
DATA_DIR = TEST_ROOT / "data"
TESTS_DIR = TEST_ROOT / "tests"
RESULTS_DIR = TEST_ROOT / "results"
REPO_ROOT = TEST_ROOT.parent.parent


def compile_rigs() -> tuple[Path, Path]:
    main_exe = SCRIPTS_DIR / "rig_main.exe"
    ref_exe = SCRIPTS_DIR / "rig_ref.exe"

    common_srcs = [
        str(REPO_ROOT / "src" / "GameLogic.cpp"),
        str(REPO_ROOT / "src" / "GameParser.cpp"),
        str(SCRIPTS_DIR / "rig.cpp"),
    ]
    common_flags = [
        "g++",
        "-std=c++20",
        "-O2",
        "-I",
        str(REPO_ROOT / "include"),
    ]

    cmd_main = [*common_flags, *common_srcs, "-o", str(main_exe)]
    cmd_ref = [
        *common_flags,
        "-DUSE_REFERENCE",
        "-I",
        str(SCRIPTS_DIR),
        *common_srcs,
        "-o",
        str(ref_exe),
    ]

    for label, cmd in (("rig_main.exe", cmd_main), ("rig_ref.exe", cmd_ref)):
        print(f"Building {label}...")
        proc = subprocess.run(cmd, cwd=REPO_ROOT, capture_output=True, text=True)
        if proc.returncode != 0:
            print(proc.stdout)
            print(proc.stderr, file=sys.stderr)
            raise RuntimeError(f"Compilation failed for {label}")

    return main_exe, ref_exe


def normalize_output(text: str) -> str:
    return text.replace("\r\n", "\n")


def run_single_test(
    in_path: Path, main_exe: Path, ref_exe: Path, out_base: Path
) -> str:
    in_text = in_path.read_text(encoding="utf-8")
    out_base.parent.mkdir(parents=True, exist_ok=True)

    proc_main = subprocess.run(
        [str(main_exe)], cwd=REPO_ROOT, input=in_text, capture_output=True, text=True
    )
    proc_ref = subprocess.run(
        [str(ref_exe)], cwd=REPO_ROOT, input=in_text, capture_output=True, text=True
    )

    main_out = normalize_output(proc_main.stdout)
    ref_out = normalize_output(proc_ref.stdout)
    out_base.with_suffix(".main.out").write_text(main_out, encoding="utf-8")
    out_base.with_suffix(".ref.out").write_text(ref_out, encoding="utf-8")

    diff_file = out_base.with_suffix(".diff")
    if proc_main.returncode != 0 or proc_ref.returncode != 0:
        err_msg = (
            f"main rc={proc_main.returncode} stderr:\n{proc_main.stderr}\n"
            f"ref rc={proc_ref.returncode} stderr:\n{proc_ref.stderr}\n"
        )
        diff_file.write_text(err_msg, encoding="utf-8")
        return "RE"

    if main_out != ref_out:
        diff_lines = difflib.unified_diff(
            ref_out.splitlines(keepends=True),
            main_out.splitlines(keepends=True),
            fromfile=f"{in_path.stem}.ref.out",
            tofile=f"{in_path.stem}.main.out",
        )
        diff_file.write_text("".join(diff_lines), encoding="utf-8")
        return "WA"

    if diff_file.exists():
        diff_file.unlink()
    return "AC"


def collect_inputs(explicit_paths: list[str]) -> list[Path]:
    if explicit_paths:
        paths = []
        for raw in explicit_paths:
            p = Path(raw)
            if not p.is_absolute():
                p = Path.cwd() / p
            paths.append(p.resolve())
        return paths
    return sorted(TESTS_DIR.rglob("*.in"))


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Run Board vs BoardReference differential tests."
    )
    parser.add_argument(
        "inputs",
        nargs="*",
        help="Optional .in files to run (defaults to all *.in under tests/game-logic-tests/tests).",
    )
    parser.add_argument(
        "--no-build",
        action="store_true",
        help="Skip compiling rig_main.exe and rig_ref.exe.",
    )
    parser.add_argument(
        "--build-only",
        action="store_true",
        help="Compile both rigs and exit.",
    )
    args = parser.parse_args()

    if args.no_build:
        main_exe = SCRIPTS_DIR / "rig_main.exe"
        ref_exe = SCRIPTS_DIR / "rig_ref.exe"
    else:
        main_exe, ref_exe = compile_rigs()

    if args.build_only:
        print("Build succeeded.")
        return 0

    in_files = collect_inputs(args.inputs)
    if not in_files:
        print(f"No .in test files found in {TESTS_DIR}.")
        return 0

    RESULTS_DIR.mkdir(parents=True, exist_ok=True)
    counts = {"AC": 0, "WA": 0, "RE": 0}
    summary_lines = []

    for in_path in in_files:
        try:
            rel = in_path.relative_to(TESTS_DIR)
            out_dir = RESULTS_DIR / rel.with_suffix("")
            label = rel.as_posix()
        except ValueError:
            out_dir = RESULTS_DIR / in_path.stem
            label = in_path.name
        out_base = out_dir / in_path.stem

        verdict = run_single_test(in_path, main_exe, ref_exe, out_base)
        counts[verdict] += 1
        line = f"[{verdict}] {label}"
        summary_lines.append(line)
        print(line)

    summary_footer = (
        f"\nTotal: {len(in_files)} | AC: {counts['AC']} | "
        f"WA: {counts['WA']} | RE: {counts['RE']}\n"
    )
    print(summary_footer.strip())
    (RESULTS_DIR / "summary.txt").write_text(
        "\n".join(summary_lines) + "\n" + summary_footer, encoding="utf-8"
    )

    return 0 if counts["WA"] == 0 and counts["RE"] == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
