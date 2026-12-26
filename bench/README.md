# /bench/

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../assets/readme-white.svg">
    <img src="../assets/readme.svg" alt="readme" width="300">
  </picture>
</p>

`bench.rs` runs the *same* Chudnovsky code on every compiled-in
backend at each requested digit count, verifies all backends
(and the independent Python fixture, when present) agree
digit-for-digit, and prints a Markdown table with per-phase
timings. `run.sh` executes it and appends a dated entry to
`RESULTS.md`. A failing verification exits non-zero and blocks
the table — no number is ever printed for a wrong answer.

```sh
./bench/run.sh                                    # appends an entry (default: 1k–1M, 1 thread, repeat 5)
./bench/run.sh --threads 4 --digits 1000000       # forwarded to bench
cargo run --release --features rug,malachite --bin bench -- --digits 1000000 --repeat 5
```

`--repeat` defaults to 5: single runs on frequency-scaling CPUs
vary ±30%, which swamps the few-percent effects most
optimizations target. Compare with interleaved runs, and record
ranges, not single samples. Argument errors (missing values,
`--repeat 0`, `--threads 0`) are exit-2 usage errors; thread
requests are clamped to available parallelism.

## What the timer measures

CLI `time_ms` and the bench "median total" cover **computation
only**: binary splitting + sqrt/divide + decimal conversion
(the conversion happens inside `compute_pi_timed`, before the
result string is returned). The phase columns sum to the total
on multi-threaded runs too, because the overlapped sqrt is
reported as its critical-path tail. **Printing is excluded**
(verified with a deliberately stalled stdout reader: wall 4.45 s,
reported `time_ms=438`, Dec 9).

## Performance (author's i3-10100, 4 cores / 8 threads)

Headline target from the spec: **1M digits in ~1 s**
single-threaded. Numbers are **not** comparable across machines;
the full dated log with methodology is in [RESULTS.md](RESULTS.md).

| digits | backend | threads | total | binary splitting | sqrt+divide | decimal |
|---:|---|---:|---:|---:|---:|---:|
| 100,000 | malachite | 1 | 29 ms | 16 ms | 7 ms | 5 ms |
| 100,000 | rug | 1 | 32 ms | 19 ms | 7 ms | 4 ms |
| 100,000 | num-bigint | 1 | 102 ms | 34 ms | 56 ms | 10 ms |
| 1,000,000 | malachite | 1 | **497 ms** | 309 ms | 101 ms | 85 ms |
| 1,000,000 | rug | 1 | **643 ms** | 396 ms | 143 ms | 100 ms |
| 1,000,000 | num-bigint | 1 | 3,361 ms | 1,176 ms | 1,791 ms | 336 ms |
| 1,000,000 | malachite | 4 | 247 ms | 126 ms | 61 ms | 61 ms |
| 1,000,000 | malachite | 8 | 279 ms | 153 ms | 63 ms | 64 ms |
| 1,000,000 | rug | 4 | 293 ms | 165 ms | 74 ms | 53 ms |
| 1,000,000 | num-bigint | 4 | 2,155 ms | 517 ms | 1,414 ms | 201 ms |
| 10,000,000 | malachite | 8 | 4,421 ms | 2,065 ms | 1,224 ms | 1,130 ms |
| 100,000,000 | malachite | 8 | 72.5 s | 39.7 s | 16.0 s | 16.7 s |
| 100,000,000 | rug | 8 | 107.5 s | 56.3 s | 25.0 s | 26.2 s |

(1M rows re-measured 2026-12-26, repeat-5 medians; Dec 9 rows
are Fedora measurements on the same CPU model. This session's
frequency scaling swung the same binary's 1M/4t median between
247 and 298 ms within the hour.)

- Both fast backends meet the 1 s target **single-threaded**
  (malachite fastest, and pure Rust). 4 threads ≈ 8 threads on
  this hyperthreaded i3.
- num-bigint is 6.8× slower at 1M (was 13.7× before the Dec 26
  Newton-sqrt change): no FFT multiplication, so its sqrt was
  ~3.1 s of its phase; the trait-level precision-doubling Newton
  sqrt (num-bigint opt-in) brought the isolated 1M-digit sqrt
  from ~4.4 s to ~1.0 s. Its remaining division is still the
  backend's (~259 ms class). See RESULTS.md 2026-12-26 entry.
- The sqrt is overlapped with binary splitting on multi-threaded
  runs; the final multiply/divide remains a serial tail (~25%
  of the 4-thread total at 1M for the fast backends) — the named
  next frontier.
- Decimal conversion is not the bottleneck at 1M for any
  backend; at 10M+ it grows but stays behind binary splitting.
- Correctness of the full 1M was diffed against external
  sources (Peter Trüb's pi2e/y-cruncher digits and OEIS
  A000796), all 1,000,001 digits identical — see
  [../fixtures/README.md](../fixtures/README.md).

One optimization per commit, with before/after numbers recorded
in `RESULTS.md` (see [../AGENTS.md](../AGENTS.md)).
