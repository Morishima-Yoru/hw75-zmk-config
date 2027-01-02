#!/usr/bin/env bash
# Run host tests and mechanical style checks. Run in WSL/Linux with gcc, make, python3.
set -euo pipefail

repo_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$repo_dir"

make -C tests/host clean test
python3 scripts/lint_style.py
