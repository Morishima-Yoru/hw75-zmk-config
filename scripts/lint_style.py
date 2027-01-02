#!/usr/bin/env python3
"""Mechanical style checks for tracked C sources.

Rules (mirroring .editorconfig and recurring review nits):
  - final newline present
  - no trailing whitespace or consecutive blank lines
  - lines at most 100 columns (tabs expand to 8)
  - tabs for indentation, except block comments and macro continuations
"""

import subprocess
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent

# Generated bitmap rows; kept as 16 bytes per line.
LINE_LENGTH_EXEMPT = {
    "config/boards/arm/hw75_dynamic/app/screen/pet_cat_frames.c",
}

# Upstream driver written with 4-space indentation before this repo's lint rules.
INDENT_EXEMPT = {
    "config/drivers/kscan/kscan_gpio_74hc165.c",
}


def tracked_c_files():
    out = subprocess.check_output(["git", "ls-files", "*.c", "*.h"], cwd=REPO_ROOT, text=True)
    return out.split()


def check_file(rel_path, issues):
    path = REPO_ROOT / rel_path
    text = path.read_text(encoding="utf-8", newline="").replace("\r\n", "\n")

    if not text.endswith("\n"):
        issues.append((rel_path, 0, "missing final newline"))
    if "\n\n\n" in text:
        issues.append((rel_path, 0, "consecutive blank lines"))

    prev_continuation = False
    for number, line in enumerate(text.splitlines(), 1):
        if line != line.rstrip(" \t"):
            issues.append((rel_path, number, "trailing whitespace"))
        if rel_path not in LINE_LENGTH_EXEMPT and len(line.expandtabs(8)) > 100:
            issues.append(
                (rel_path, number, f"line longer than 100 columns ({len(line.expandtabs(8))})")
            )
        stripped = line.lstrip()
        if (
            rel_path not in INDENT_EXEMPT
            and line.startswith(" ")
            and stripped
            and not prev_continuation
            and not stripped.startswith(("*", "/*", "//"))
        ):
            issues.append((rel_path, number, "space indentation (use tabs)"))
        prev_continuation = line.rstrip().endswith("\\")


def main():
    issues = []
    for rel_path in tracked_c_files():
        check_file(rel_path, issues)

    for rel_path, line, message in issues:
        location = f"{rel_path}:{line}" if line else rel_path
        print(f"{location}: {message}", file=sys.stderr)

    if issues:
        print(f"style check failed with {len(issues)} issue(s)", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
