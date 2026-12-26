# /src/chudnovsky/

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../../assets/readme-white.svg">
    <img src="../../assets/readme.svg" alt="readme" width="300">
  </picture>
</p>

Pi via the Chudnovsky series with binary splitting, written once
against the [`BigIntBackend`](../backend/README.md) trait. The module
doc comment at the top of `mod.rs` is the full derivation; this
README is the map.

## How it works (the 2-minute version)

The series converges at ~14.18 digits per term, so 1M digits needs
~70,500 terms. Adding terms one at a time as rationals would pay a
huge common denominator per term; **binary splitting** instead walks
a binary tree over the term range `[0, N)`. Each node returns three
big integers `(P, Q, T)` summarising its slice (leaves use
`p(k) = (6k-5)(2k-1)(6k-1)`, `q(k) = k³·640320³/24`,
`t(k) = (13591409 + 545140134k)·p(k)·(-1)^k`); children combine with
`P = P₁P₂`, `Q = Q₁Q₂`, `T = T₁Q₂ + P₁T₂`. Multiplications happen on
balanced operands — `split_mid` halves cumulative leaf *bits*
(not term count) so neither half dominates. At the root:
`pi = 426880·√10005·Q/T`, scaled at `digits + GUARD_DIGITS` (20)
guard digits, then truncated.

## What's in `mod.rs`

- **Leaves** (`leaf`, `leaf_block`): ≤32-term blocks folded with
  single-limb in-place multiplies avoid per-leaf allocations;
  an `i128` fast path covers all feasible term indices, with a
  generic-backend fallback above ~100M digits.
- **Sequential/parallel splitting** (`bs`, `bs_par`): a
  work-stealing rayon tree; `combine_par` fans the four top-level
  multiplies of a combine out as nested joins. Thread counts are
  clamped to available parallelism (`clamp_threads`) — an
  unbounded `--threads 9999` once spent 18.7 s just spawning
  workers. Ranges below ~1024 terms, `threads == 1`, and wasm32
  always take the sequential path.
- **Sqrt overlap**: the scaled `√10005` factor depends only on the
  digit count, so on multi-threaded native runs it computes on its
  own worker while binary splitting runs (binary splitting yields
  one worker to it above 4 threads; below that it oversubscribes
  by one). `--threads 1` stays strictly single-threaded.
- **Decimal conversion** (`decimal_string_parallel`): parallel
  divide-and-conquer over a shared `Arc`-cached table of powers
  of ten, native conversion below 8192 digits. The final
  multiply/divide remains a serial tail — roughly a quarter of
  the 4-thread total at 1M digits for the fast backends.
- **Checkpointed chunked schedule** (`binary_splitting_chunked`,
  used when checkpointing or `--progress` is requested): the term
  range runs in chunks, each finished chunk appended to the
  checkpoint file as a decimal `(P, Q, T)` record with an FNV-1a
  integrity field and fsynced; `resume` skips chunks already on
  disk and refuses corrupt/mismatched files; a signal handler
  (CLI-installed) sets `INTERRUPTED`, polled between chunks.
  Chunks combine pairwise-balanced (`combine_all`). The file is
  deleted on success.
- **Phase timings** (`Timings`): binary splitting / sqrt+divide
  (critical-path tail when overlapped) / decimal conversion.
  On wasm32 the timers are no-ops (`Instant::now()` panics
  there); the demo page times in JavaScript.

Public entry points: `compute_pi` (single-threaded),
`compute_pi_timed` (threads + timings), `compute_pi_timed_ex`
(checkpoint options + progress callback, returns `Err` on
interruption).

## `agm.rs` — independent cross-check

Gauss–Legendre (AGM) pi in scaled fixed point. It shares the
backend trait but no formulas with the Chudnovsky path, so
agreement between them validates the mathematics, not just the
code (the Python fixtures share the Chudnovsky formulas). Slower
— a full-size sqrt per iteration — so it runs as `--algorithm agm`
for verification sizes. Tests pin it against the 1k/10k fixtures
on every backend.

## Correctness

Fixtures at 1k/10k (default tests) and 100k/1M (`--ignored` heavy
gates) live in [../../fixtures/](../../fixtures/README.md);
every compiled backend must produce identical output. A failing
correctness test blocks optimization work.
