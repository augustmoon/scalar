# `src/cli/` — the `scalar` binary

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../../assets/readme-white.svg">
    <img src="../../assets/readme.svg" alt="readme" width="300">
  </picture>
</p>

Hand-rolled argument parsing (no clap — deliberately, to keep the
dependency surface at the backends + rayon/sha2/libc) in a pure,
unit-tested `parse_args`, with `main_from_args` as the thin shell
that executes it. All stdout output goes through one locked-write
helper: a broken pipe (`scalar 1M | head -c 100`) exits 0 quietly
instead of panicking.

## Usage

```sh
scalar <digits> [--backend rug|malachite|num-bigint] [--threads N] [--timings] [--json]
               [--digits-only] [--output FILE] [--round] [--sha256]
               [--progress] [--checkpoint-path FILE] [--resume] [--chunks N]
               [--algorithm chudnovsky|agm]
scalar verify <digits> --reference <file>
```

`<digits>` is the number of digits *after* the decimal point.
Flags accept both `--flag value` and `--flag=value`. Defaults:
fastest compiled-in backend (malachite first — see
[../backend/README.md](../backend/README.md)), thread count =
physical cores where detectable (else available parallelism),
requests clamped to available parallelism.

| Flag | Effect |
|---|---|
| (default) | One line: `3.<digits> time_ms=<elapsed>` (computation only; printing excluded) |
| `--timings` | Per-phase breakdown (binary splitting / sqrt+divide / decimal) on stderr |
| `--json` | Machine-readable result object (digits, backend, effective threads, phase ms) |
| `--digits-only` | Just `3.<digits>` — for piping into files without the `time_ms=` suffix |
| `--output FILE` | Digits written atomically (temp file + rename in the same directory) |
| `--round` | Round to nearest instead of truncating (reuses the guard digit: computes `digits+1`, rounds the string) |
| `--sha256` | Only the SHA-256 hex of the digit string (no decimal point) — comparable to `fixtures/checksums.sha256` |
| `--progress` | Chunk-completion percentage on stderr (forces the chunked schedule; see ../chudnovsky/README.md) |
| `--checkpoint-path FILE` | Persist each finished chunk; SIGINT/SIGTERM then exit 3 with the checkpoint intact |
| `--resume` | Continue from the checkpoint file (default path: `<output>.ckpt`, else `./scalar-checkpoint.ckpt`) |
| `--chunks N` | Chunk count for checkpointing/progress (default 64) |
| `--algorithm agm` | Gauss–Legendre cross-check instead of Chudnovsky (single-threaded; no checkpointing) — see ../chudnovsky/agm.rs |

Checkpointed runs show progress automatically. The default
checkpoint filename derives from `--output` when present.

## `verify` mode

`scalar verify <digits> --reference FILE [--backend …] [--threads …]`
computes `digits` digits (truncated) and compares against the
reference file (fixture format: digit string, optional decimal
point/whitespace). Without `--reference` it defaults to
`fixtures/pi_<digits>.txt` relative to the working directory.
Prints `OK: …` on match.

## Exit codes

| Code | Meaning |
|---:|---|
| 0 | success (including broken-pipe early exit) |
| 1 | verify mismatch, or IO error (output write, stdout write) |
| 2 | usage error or runtime error (unknown/uncompiled backend, unreadable/corrupt/mismatched checkpoint, …) |
| 3 | interrupted (SIGINT/SIGTERM) with checkpoint saved — resume with `--resume` |

## Programmatic use

`compute(digits, backend, threads)` is the stable dispatch used by
`bench/`; `compute_full` adds algorithm/checkpoint/progress.
`run(digits)` is a historical one-line formatter kept for
compatibility. `take_flag_value` is shared with the bench harness
so both parsers accept `--flag=value` and reject missing values
the same way.
