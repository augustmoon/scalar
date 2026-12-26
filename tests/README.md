# /tests/
<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../assets/readme-white.svg">
    <img src="../assets/readme.svg" alt="readme" width="300">
  </picture>
</p>

`cli_e2e.rs` drives the compiled `scalar` and `bench` binaries
(via Cargo's `CARGO_BIN_EXE_*` env vars) the way a user would:
stdout formats, files, exit codes, and failure behaviour. Unit
tests live next to the code they test (`#[cfg(test)]` modules in
`src/`); this folder covers the seams between processes.

## What's covered

- Default output format (`3.<digits> time_ms=…`) and
  `--digits-only` (exact digits, no suffix).
- `--round` (10 decimals of pi rounds `…6535` → `…6536`).
- `--sha256` against `fixtures/checksums.sha256`.
- `--output FILE`: file contains digits only, stdout empty
  (atomic write).
- `verify`: exit 0 + `OK` on a matching reference, exit 1 +
  `MISMATCH` on a corrupted one.
- `--algorithm agm` agrees with the fixture at 1k digits.
- `--threads 9999` is clamped (JSON never reports 9999).
- Checkpointed run completes and deletes its checkpoint file.
- Broken pipe: reader closes after 10 bytes of a 200k-digit
  output; the process must exit **0**, not panic (101).
- Bench parser regressions: `--digits` with no value,
  `--repeat 0`, `--threads 0`, `--digits abc` are exit-2 usage
  errors whose stderr contains no `panicked`; `--flag=value`
  forms work.

## Running

```sh
cargo test --release                 # includes this file (9 tests)
cargo test --release --features rug,malachite
```

Tests use the default backend unless stated, keep digit counts
≤200k except where the point is large output, and write scratch
files under the system temp dir (cleaned up by the tests).
