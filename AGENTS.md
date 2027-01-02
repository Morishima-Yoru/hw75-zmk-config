# HW-75 ZMK config agent guide

Navigation pointers for agents working in this repository.

- Pure model seams: `config/models/*.c`, public headers in
  `config/models/include/app/`, host tests in `tests/host/test_<stem>.c` with
  shared macros in `tests/host/test.h`. See `docs/models.md` for the model index
  and persisted/ABI invariants.
- Conventions and review rules: `CODING_STANDARDS.md`.
- Commands (run in WSL `archlinux`; the scripts contain the full build steps):
  - `make -C tests/host clean test` — build and run host tests.
  - `scripts/check.sh` — host tests plus `scripts/lint_style.py`.
  - `scripts/build-dynamic.sh [tag]` — sync `config/` into `~/hw75-zmk-build`,
    build `hw75_dynamic@B`, verify board/DTS, write a validated
    `.artifact/hw75_dynamic_B_<tag>_<date>.{uf2,bin}`, and print SHA-256.
- Review hand-off: write the diff to a temp file (`git diff <base>..HEAD > <path>`)
  and pass that path plus `git diff --stat` to reviewer sub-agents instead of
  reading large diffs in the main context. Prefer the `grep` and `view` tools
  over PowerShell `Select-String`/`Get-Content`.
- Standards reviewer: point it at `CODING_STANDARDS.md` and `scripts/check.sh`.
- Worktrees: parallel candidate branches live in `../.worktrees/<name>`. After
  merging and pushing, run `git worktree remove ../.worktrees/<name>` and
  `git branch -d <branch>`.
- Local hook: `git config core.hooksPath .githooks` runs `scripts/check.sh`
  before each commit (delegates to WSL on Windows).
