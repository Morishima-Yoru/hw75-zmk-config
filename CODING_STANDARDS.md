# Coding Standards

Judgement-call rules for implementing and reviewing changes in this repository.
Mechanical checks (host tests, whitespace, blank lines, line length, indentation)
live in `scripts/check.sh`; run it before committing or pushing.

## Pure models (`config/models/`)

- Models are pure C11: no Zephyr, ZMK, LVGL, driver, timer, or log headers; time
  and hardware values arrive as arguments.
- Public headers live in `config/models/include/app/`; tests live in
  `tests/host/test_<stem>.c`; register new sources in `config/models/CMakeLists.txt`.
  Guard board-specific models with `CONFIG_BOARD_HW75_DYNAMIC`.
- Document non-obvious interface semantics in the header: validation order,
  what is left untouched on failure, sentinel values, overflow/promotion rules,
  and duplicate-key precedence.
- Delete unused functions, aliases, and pass-through wrappers instead of keeping
  them "for compatibility". Keep one shared helper rather than duplicating the
  same loop or check.

## Adapters (drivers, board and app glue)

- Preserve hardware-facing behaviour exactly: log levels and messages, error
  returns, call/lock/timer ordering, DT macros, and device APIs. Fixing an
  outright typo in a log message is fine.
- Map every model result to the original behaviour; do not silently collapse
  error cases. Log invalid configuration paths that previously logged.
- Add a `BUILD_ASSERT` in the adapter for every Zephyr type size or layout the
  model contract depends on (for example `sizeof(struct led_rgb)` versus the
  remap pixel size, or persisted record sizes).

## Host tests (`tests/host/`)

- Test behaviour through the model's public interface. Cover boundary, failure,
  collision, duplicate-key, and integer-promotion overflow cases, not just the
  happy path.
- Do not add tests that restate a constant, duplicate another test's assertions,
  or assert a tautology. Keep regression tests for fixed bugs.
- Do not assert implementation details that the header contract does not promise.

## Style and review

- Follow `.editorconfig` and `.clang-format`; match surrounding include
  grouping. Formatting and whitespace belong to `scripts/lint_style.py`, not to
  review comments.
- The Standards reviewer reads this file and runs `scripts/check.sh`; report
  judgement-call findings, not mechanical ones.
