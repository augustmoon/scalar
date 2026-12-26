# Benchmark log

Per the build spec: every entry records digits, time, backend, commit
and CPU. One optimization per commit, with before/after numbers in the
commit message. Publish comparisons honestly, including where a
backend loses — the baseline (num-bigint) is expected to lose badly at
large digit counts because it has no FFT multiplication; that is the
point of the comparison.

Run `./bench/run.sh` to append a new entry. The harness refuses to
print a table (exit 1) if any backend disagrees with the independent
fixture digits.

## Machine (all entries below — these numbers are NOT comparable to
## runs on other machines)

- Host: `fedora` (the author's Fedora box)
- OS: Fedora Linux 45 (Forty Five), x86_64; kernel 7.3.8-300.fc45.x86_64
- CPU: Intel(R) Core(TM) i3-10100 CPU @ 3.60GHz — 4 cores / 8 threads
  (the i3 class named in the spec's 1-second target), reported scaling
  97%, max 4.30 GHz; aggressive frequency scaling is the likely cause
  of the run-to-run variance noted below
- RAM: 7.6 GiB

Every scripted and session entry in this log was measured on this
machine. `bench/run.sh` now records OS + kernel in each new entry.

## What the timer measures (read before quoting a number)

- CLI `time_ms` and the bench "median total" cover **computation
  only**: binary splitting + sqrt/divide + **decimal conversion**
  (the conversion happens inside `compute_pi_timed`, before the
  result string is returned). The three phase columns therefore sum
  to the total (e.g. malachite 1M, 1 thread: 268 + 84 + 71 = 423 ms).
- **Printing is excluded.** In `src/cli/mod.rs` the elapsed time is
  captured before the `println!`; in `bench/bench.rs` it is captured
  immediately after `compute()` returns, before any output. Proof
  (2026-12-09): with the stdout reader sleeping 4 s before reading
  (FIFO), wall time was 4.449 s but the `time_ms=438` inside the
  output still measured only the computation.
- So the headline numbers include decimal conversion — the strict
  reading. Excluding conversion, malachite 1M single-threaded would
  be ~332 ms (253 + 79); either way it is under the 1 s target.

## How to read the phase columns

- **binary splitting** — evaluating (P, Q, T) over all terms.
- **sqrt+divide** — the final `426880 * sqrt(10005 * 10^(2n)) * Q / T`.
  On multi-threaded native runs the sqrt is overlapped with binary
  splitting (since 2026-12-11), so this column is the critical-path
  tail: any remaining sqrt wait plus the final multiply/divide. The
  columns still sum to the total.
- **decimal conversion** — turning the final integer into a decimal
  string. The spec calls this out explicitly: if the backend's native
  conversion is the bottleneck at 1M+ digits, a divide-and-conquer
  conversion is required (num-bigint has one; see
  `src/backend/num_bigint_backend.rs`).

Entries are appended below by `bench/run.sh`.

## 2026-12-09T19:08:52+05:30 — commit 9223b30 (+ uncommitted working-tree changes)

- CPU: Intel(R) Core(TM) i3-10100 CPU @ 3.60GHz
- Threads: see the per-row column (bench --threads, default 1 here unless forwarded)
- Features: rug,malachite,num-bigint (whatever is compiled in; unavailable backends are skipped)

| digits | backend | threads | median total (ms) | binary splitting (ms) | sqrt+divide (ms) | decimal conversion (ms) | verified |
|---:|---|---:|---:|---:|---:|---:|:---:|
| 1000 | rug | 1 | 0 | 0 | 0 | 0 | yes |
| 1000 | malachite | 1 | 0 | 0 | 0 | 0 | yes |
| 1000 | num-bigint | 1 | 0 | 0 | 0 | 0 | yes |
| 10000 | rug | 1 | 0 | 0 | 0 | 0 | yes |
| 10000 | malachite | 1 | 1 | 0 | 0 | 0 | yes |
| 10000 | num-bigint | 1 | 3 | 0 | 2 | 0 | yes |
| 100000 | rug | 1 | 24 | 13 | 6 | 3 | yes |
| 100000 | malachite | 1 | 23 | 12 | 6 | 4 | yes |
| 100000 | num-bigint | 1 | 144 | 25 | 103 | 14 | yes |
| 1000000 | rug | 1 | 528 | 338 | 108 | 81 | yes |
| 1000000 | malachite | 1 | 406 | 253 | 79 | 73 | yes |
| 1000000 | num-bigint | 1 | 5561 | 989 | 4021 | 550 | yes |

## 2026-12-09T19:09:01+05:30 — commit 9223b30 (+ uncommitted working-tree changes)

- CPU: Intel(R) Core(TM) i3-10100 CPU @ 3.60GHz
- Threads: see the per-row column (bench --threads, default 1 here unless forwarded)
- Features: rug,malachite,num-bigint (whatever is compiled in; unavailable backends are skipped)

| digits | backend | threads | median total (ms) | binary splitting (ms) | sqrt+divide (ms) | decimal conversion (ms) | verified |
|---:|---|---:|---:|---:|---:|---:|:---:|
| 1000000 | malachite | 8 | 329 | 149 | 106 | 73 | yes |
| 1000000 | rug | 8 | 349 | 138 | 127 | 83 | yes |
| 10000000 | malachite | 8 | 4421 | 2065 | 1224 | 1130 | yes |
| 10000000 | rug | 8 | 6845 | 3072 | 2186 | 1587 | yes |

## Session notes (same day, same machine, runs described)

These were measured interactively with the same bench binary while
developing; the two scripted entries above are the canonical log.

- **M2 verdict (1M digits, 1 thread): malachite 402–406 ms, rug
  528–536 ms, num-bigint 5,561–5,599 ms.** The headline target
  (~1 s on the author's i3) is met single-threaded by both fast
  backends; malachite is fastest here and is pure Rust, so it is the
  recommended default where its LGPL terms are acceptable, with rug
  the pick if GMP's exact behaviour/licence is preferred. num-bigint
  loses exactly where expected: no FFT multiplication, and its
  sqrt/divide phase (4.0 s of its 5.6 s) is the bottleneck. Decimal
  conversion is *not* the bottleneck for malachite/rug at 1M
  (70–82 ms, subquadratic native conversion); num-bigint's adapter
  uses a divide-and-conquer conversion (550 ms at 1M) instead of its
  quadratic native one. At 10M digits decimal conversion grows to
  1.1–1.6 s — worth watching at 100M, still not dominant.
- **M3 parallelism:** chunk-parallel binary splitting alone gave
  malachite bs 251→166 ms (8 threads) — the sequential pairwise
  reduction capped the speedup. Parallelising the reduction levels
  (one optimization, this session) improved repeat-3 medians to
  malachite bs 166→**93 ms** / total 328→**249 ms**, rug bs 218→**132 ms**
  / total 415→**331 ms**. Single-run 8-thread totals vary
  (malachite 249–329 ms; CPU frequency scaling on this machine is
  aggressive) — treat parallel numbers as ±30 %. Remaining
  sequential floor: sqrt+divide (~80–120 ms) and decimal conversion
  (~70–85 ms) at 1M.
- **Stretch goal, 100M digits (8 threads, this machine):**
  malachite **72,513 ms** (bs 39,720 / sqrt+divide 16,036 / decimal
  16,723), rug **107,542 ms** (56,310 / 25,003 / 26,185) — and the
  harness verified the two independent implementations produced
  identical 100M-digit output. No fixture exists at 100M; the
  cross-backend agreement plus the 1M-vs-Python gate is the evidence.
- **WASM smoke test (M4):** module instantiated under Node;
  100k digits matched `fixtures/pi_100000.txt` exactly in 625 ms
  (single-threaded WASM, malachite). Native malachite does the same
  in ~23 ms; the ~25× WASM gap is expected (no SIMD/threads).

Build note for reproducing the rug numbers on this machine: the
bundled-GMP build needs `m4`, which was absent; it was supplied from
an extracted Fedora `m4` RPM under `/tmp` (no system install). On a
normal dev machine install `gmp-devel` (or `m4`) — see README.

## External 1M cross-check (2026-12-09) — second source, full diff

Done in response to review: the 1M digits were diffed against sources
independent of this repo (not just the first 1,000 digits, and not
just our own Python fixture), using `fixtures/check_external.py`:

- **pi2e world-record dataset (y-cruncher):**
  `https://pi2e.ch/blog/wp-content/uploads/2017/03/pi_dec_1m.txt` —
  Peter Trüb's 22.4-trillion-digit record, computed with y-cruncher
  0.7.1 (see pi2e.ch blog, 2016-07-29). File is `3.` + 1,000,000
  digits. Normalized (decimal point removed): 1,000,001 chars,
  SHA-256 `130203eb055a962b8441af76c22b75627ec18c672a485904e567f59251e8ee18`.
- **OEIS A000796 b-file:** `https://oeis.org/A000796/b000796.txt` —
  that b-file carries 20,000 digits (the `n a(n)` lines, leading `3`
  included). It matches the prefix of both other strings exactly
  (SHA-256 of those 20,000 digits:
  `e636928b1e294d3c427b51f6dd588fe9a6dbdf273a2e693a1cbd2df22597c631`).

Result: **identical, all 1,000,001 digits** — fixture (independent
Python), fresh CLI output (malachite, 1M), pi2e/y-cruncher file, and
the OEIS prefix all agree. SHA-256 of the full digit string
(no decimal point) in every case:
`130203eb055a962b8441af76c22b75627ec18c672a485904e567f59251e8ee18`.

## 2026-12-09T19:25:05+05:30 — commit 9223b30 (+ uncommitted working-tree changes)

- CPU: Intel(R) Core(TM) i3-10100 CPU @ 3.60GHz
- OS: Fedora Linux 45 (Forty Five) (x86_64), kernel 7.3.8-300.fc45.x86_64
- Threads: see the per-row column (bench --threads, default 1 here unless forwarded)
- Features: rug,malachite,num-bigint (whatever is compiled in; unavailable backends are skipped)

| digits | backend | threads | median total (ms) | binary splitting (ms) | sqrt+divide (ms) | decimal conversion (ms) | verified |
|---:|---|---:|---:|---:|---:|---:|:---:|
| 1000000 | num-bigint | 8 | 5215 | 547 | 4122 | 545 | yes |

## Review checks (2026-12-09): ratio definition, thread effect, sqrt profile

- **Ratio definition.** The "~13×" claim compares like with like:
  *totals including decimal conversion*, 1 thread, 1M digits, same
  machine/binary — malachite 406 ms vs num-bigint 5,561 ms =
  **13.7×** (scripted entry above). A later single CLI spot run
  gave malachite 423 ms → 13.1×. It is *not* num-bigint's binary
  splitting (989 ms) being compared to malachite's total.
- **8-thread row really is parallel.** Sampling `/proc/<pid>/stat`
  + `status` every 50 ms during 1M-digit runs: `threads=8` peaked
  at **12 concurrent threads**, 5.87 CPU-s over 5.29 s wall;
  `threads=1` control never exceeded 1 thread (0.98 CPU/wall).
  The modest wall gain (5,561→5,215 ms) is Amdahl, not a no-op:
  only binary splitting moves (989→547 ms, the phase the thread
  count touches), while sqrt+divide (~4.1 s) and decimal conversion
  are serial in Scalar's code path for every backend.
- **Sub-step micro-profile of the sqrt+divide phase** (single run
  per backend, Fedora box; sqrt input at the exact real size,
  division/multiply operands synthetic dense same-digit-length
  values — 3.06M-digit ÷ 2.06M-digit, quotient 1,000,001 digits):

  | backend | pow10(1M) | square | sqrt | divide | mul(sqrt·Q) |
  |---|---:|---:|---:|---:|---:|
  | malachite | 5 ms | 7 ms | 27 ms | 38 ms | 13 ms |
  | rug | 6 ms | 10 ms | 30 ms | 51 ms | 21 ms |
  | num-bigint | 40 ms | 52 ms | **3,112 ms** | 259 ms | 173 ms |

  So within num-bigint's phase it is the **sqrt**, not the division,
  that dominates (~3.1 s of its ~4.0 s phase). Scalar calls
  sqrt/divide serially on one thread for all backends, so the gap
  is inside the backend algorithms. Likely cause (labelled as
  such, not profiled inside the libraries): num-bigint has no FFT
  multiplication (per the spec), so its Newton sqrt — built on
  multiply/divide steps — runs with non-FFT arithmetic, whereas
  GMP/malachite pair FFT-class multiplication with fast sqrt and
  division. The measured facts are the timings above; the internal
  mechanism is the consistent-but-unverified explanation.

## 2026-12-11 — overlap the final sqrt with binary splitting

- Change: with `--threads > 1` on native targets, `compute_pi_timed`
  starts the scaled `sqrt(10005) * 10^n` (and the 426880 multiply) on
  its own worker while binary splitting runs. The sqrt depends only on
  the digit count, not on the series. With more than four threads,
  binary splitting uses `threads - 1` workers so the run still uses the
  requested thread count; with 2–4 threads it keeps all of them and the
  sqrt oversubscribes by one, because taking a worker away from binary
  splitting costs more than the sqrt can hide (1M at 2 threads:
  ~276–286 ms with both workers on binary splitting versus ~396–403 ms
  with one). `--threads 1` is unchanged and remains strictly
  single-threaded; wasm32 has no workers. The `sqrt+divide` column is
  now the critical-path tail (any remaining sqrt wait + final
  multiply/divide), so the phase columns still sum to the total.
- Same box as the entries above (host `fedora`, i3-10100; run-to-run
  variance from frequency scaling applies). Before/after medians:

| case | before | after |
|---|---:|---:|
| 1M malachite, 8 threads | 297 ms total; 92 ms sqrt+divide | 267 ms total; 56 ms sqrt+divide |
| 10M malachite, 8 threads | 5,342 ms total; 1,293 ms sqrt+divide | 4,858 ms total; 681 ms sqrt+divide |
| 1M malachite, 1 thread | 457 ms total; 100 ms sqrt+divide | 438 ms total; 89 ms sqrt+divide |
| 1M num-bigint, 8 threads | 5,215 ms total (pre-overlap log); 4,122 ms sqrt+divide | 4,909–5,326 ms total; 3,668–4,129 ms sqrt+divide |

- Raw totals: before 1M/8t 290, 302, 329, 290, 297; 10M/8t 5,342,
  5,343; 1M/1t 460, 444, 457, 448, 533. After 1M/8t 287, 279, 259,
  269, 264, 257; 10M/8t 4,858, 4,975, 4,803; 1M/1t 439, 437.
- The 1M num-bigint after spread is wide (4.9–5.3 s): its sqrt is
  still ~3.1 s, so overlap hides only the ~0.6 s binary-splitting
  phase and contention can make the tail slower. The fast backends,
  where the sqrt is a small fraction of binary splitting, gain the
  most.

## 2026-12-12 — rayon tree + parallel combine/decimal, trait in-place ops, defaults

Five changes, each verified digit-for-digit (fixtures at 100k/1M via
the bench harness; 10M output SHA-256 identical before/after). Same
machine (`fedora`, i3-10100); this box's frequency scaling drifted
noticeably across the session (the same binary varied ±30% run to
run), so before/after claims below use interleaved runs where it
matters and ranges, not single samples. `cargo test --release` and
`--features malachite` / `--features rug,malachite` (incl. the ignored
100k gate) all pass; the Wasm demo was rebuilt with SIMD flags and
Node-verified at 1k/100k digits.

1. **Work-stealing binary splitting (rayon), replacing static chunks +
   level-synchronous reduction.** The old schedule idled workers at
   every reduction barrier and ran the root combine — four
   half-size FFT multiplies, ~30–35 ms at 1M digits — on one thread.
   `bs_par` recurses over the tree under `rayon::join` (grain
   256–4096 terms), and `combine_par` fans the four independent
   multiplications out over the pool for ranges ≥2048 terms. CPU
   accounting at 10M/8t improved from ~9.4 CPU-s to ~10.8 CPU-s per
   3.4 s wall (better occupancy, not just less work). One persistent
   pool per `compute_pi_timed` call is shared by binary splitting and
   decimal conversion; the sqrt-overlap policy (dims threads-1 above
   4 threads, oversubscribe below) is unchanged.
2. **Parallel divide-and-conquer decimal conversion** (new trait
   `divmod`, one pass; powers of ten cached/shared across nodes;
   native below 8192 digits). Dense-integer prototype first:
   sequential D&C is *slower* than malachite native (1719 vs 1017 ms
   at 10M digits) — parallelism is what pays (714 ms). In situ:
   malachite decimal 1042→631 ms at 10M/8t interleaved (-39%),
   66–71→41–47 ms at 1M/8t; rug 81→40 ms at 1M/8t; num-bigint
   550→~303 ms single-threaded (single-divmod fix in its existing
   D&C) and ~175 ms at 8 threads.
3. **Defaults fixed:** CLI default backend is now malachite (fastest
   in every table above; rug-first was stale), and the default thread
   count is physical cores via Linux sysfs topology (4 here, not 8
   logical; measured 4t≈8t). Bench harness `--repeat` now defaults
   to 5 (single runs were swamped by frequency-scaling variance).
4. **Trait in-place + small-operand ops** (`mul_assign`, `add_assign`,
   `mul_u64_inplace`, native overrides per backend) with leaf-block
   accumulation (≤32 terms folded with single-limb multiplications)
   and bit-weighted `split_mid` (halve cumulative leaf bits, not term
   count). Single-threaded effect is within noise at 1M/10M
   (±3% interleaved A/B — recorded honestly: no measurable gain with
   malachite here, though the in-place ops should help GMP allocation
   reuse; kept for that and for fewer allocations, with the generic
   fallback intact above the `i128` leaf limit).
5. **Smaller items:** `scaled_factor` uses in-place small multiplies;
   Wasm build gains `-C target-feature=+simd128,+bulk-memory` (100k
   digits in Node: 561 ms vs the 625 ms recorded at M4 — modest,
   single sample). The sqrt+divide tail itself is unchanged: backend
   Newton/reciprocal costs ≈ one FFT multiply, so no safe headroom
   short of a parallel/truncated division research project.

Interleaved before/after (medians/ranges across the session's runs):

| case | before | after |
|---|---:|---:|
| 1M malachite, 1 thread | ~385–407 ms | ~385–390 ms (unchanged, as expected) |
| 1M malachite, 8 threads | 213–222 ms; bs 104–115, decimal 66–71 | 164–185 ms (best session medians); bs 84–99, decimal 41–47 |
| 10M malachite, 8 threads | 3,385–3,464 ms; bs ~1,850, decimal ~1,040 | 2,712 ms (best) to 3,741 ms (throttled period, old binary 4,247 interleaved); decimal −33…−39% interleaved |
| 1M rug, 8 threads | 331–349 ms (earlier log) | 210–236 ms; decimal 40 ms |
| 1M num-bigint, 8 threads | 4,909–5,326 ms (sqrt-overlap log); decimal ~545 | ~4.0–4.7 s; decimal ~156–175 ms |

The phase that did *not* move is sqrt+divide (its serial
multiply/divide tail, ~40 ms at 1M and ~500–650 ms at 10M): it is now
roughly a third of the 8-thread total at 1M, behind decimal
conversion, and the next frontier if it is ever attacked.

## 2026-12-26T23:29:42+05:30 — commit 14ebbdb (+ uncommitted working-tree changes)

- CPU: Intel(R) Core(TM) i3-10100 CPU @ 3.60GHz
- OS: Arch Linux (x86_64), kernel 7.3.9-arch1-1
- Threads: see the per-row column (bench --threads, default 1 here unless forwarded)
- Features: rug,malachite,num-bigint (whatever is compiled in; unavailable backends are skipped)

| digits | backend | threads | median total (ms) | binary splitting (ms) | sqrt+divide (ms) | decimal conversion (ms) | verified |
|---:|---|---:|---:|---:|---:|---:|:---:|
| 1000 | malachite | 1 | 0 | 0 | 0 | 0 | yes |
| 1000 | rug | 1 | 0 | 0 | 0 | 0 | yes |
| 1000 | num-bigint | 1 | 0 | 0 | 0 | 0 | yes |
| 10000 | malachite | 1 | 1 | 0 | 0 | 0 | yes |
| 10000 | rug | 1 | 1 | 0 | 0 | 0 | yes |
| 10000 | num-bigint | 1 | 3 | 0 | 1 | 0 | yes |
| 100000 | malachite | 1 | 29 | 16 | 7 | 5 | yes |
| 100000 | rug | 1 | 32 | 19 | 7 | 4 | yes |
| 100000 | num-bigint | 1 | 102 | 34 | 56 | 10 | yes |
| 1000000 | malachite | 1 | 497 | 309 | 101 | 85 | yes |
| 1000000 | rug | 1 | 643 | 396 | 143 | 100 | yes |
| 1000000 | num-bigint | 1 | 3361 | 1176 | 1791 | 336 | yes |

## 2026-12-26 — post-mid-work batch: robustness, Newton sqrt, M5 product layer

Same CPU as above (i3-10100; the box now runs Arch Linux —
`run.sh` records OS per entry). Frequency-scaling variance is
large this session (the same 1M/4t malachite binary ranged
247–298 ms across repeat-5 medians within the hour), so
before/after claims below use interleaved runs or repeat-5 medians
and are labelled with their spread. `cargo test --release
--features rug,malachite` (25 lib + 9 e2e tests), clippy `-D
warnings` (all-backends and malachite-only), and `cargo fmt
--check` all pass; the wasm build (`--locked`, SIMD flags) passes
the new Node smoke test in CI (`wasm/smoke.mjs`: 100k digits PASS
in 622–855 ms under bun/deno locally).

1. **Thread-count clamp.** `--threads 9999` previously spent
   18,670 ms wall spawning rayon workers for a 25 ms computation
   (phases summed to 25 ms; pool build was in no phase).
   `clamp_threads` now clamps every entry point to
   `[1, available_parallelism]`; `--json` reports the effective
   count. Bench `--threads 0` / `--repeat 0` / missing flag values
   are usage errors (exit 2) instead of panics (regression-tested
   in `tests/cli_e2e.rs`).
2. **Broken pipe.** `scalar 1M | head -c 30` panicked
   (`failed printing to stdout`). All output now goes through a
   locked `write_all`; EPIPE exits 0. Regression-tested.
3. **Generic Newton sqrt for num-bigint** (trait
   `sqrt_newton`, precision-doubling: backend sqrt at half bits
   recursively, scale up, two Heron steps, O(n) ±1 adjustment via
   `(y±1)^2 = y^2 ± 2y + 1`). Isolated prototype at 1M-digit
   sqrt input: backend sqrt 4,361 ms → 1,038 ms (the
   non-recursive half-only variant measured 2,276 ms).
   End-to-end num-bigint 1M/1t (repeat-5): **3,361 ms**
   (bs 1,176 / sqrt+divide 1,791 / decimal 336) vs the Dec 9
   entry's 5,561 ms (989 / 4,021 / 550). malachite/rug keep their
   native sqrt (`USE_NEWTON_SQRT` is num-bigint-only opt-in);
   contract tests pin `sqrt_newton == sqrt` on every backend,
   including >16,384-bit inputs that exercise the recursion.
   The other half of that phase delta is the num-bigint decimal
   adapter caching `10^half` across recursion nodes instead of
   recomputing it via `pow` at every node.
4. **Four-way combine fan-out** in `combine_par` (nested joins:
   the four top-level multiplies no longer run as two sequential
   pairs). Interleaved A/B, 1M malachite/4t, repeat-5 medians:
   4-way 278/278/287 ms vs 2-way 279/284/298 ms — small and
   consistent, kept. `pow10_cached` now hands out `Arc`s instead
   of cloning megabyte integers per decimal node. Other magic
   numbers (`par_grain` clamp, combine threshold 2048, decimal
   8192/4096, `LEAF_BLOCK` 32) were left unchanged this round —
   no sweep claims are made for them.
5. **Product layer (M5)**: `--output FILE` (atomic tmp+rename),
   `--digits-only`, `--round` (reuses the guard digit), `--sha256`
   (fixture-checksum comparable), `verify <digits> --reference
   FILE` (exit 0/1), `--progress`, `--checkpoint-path` +
   `--resume` + `--chunks` (chunked binary splitting; each chunk
   `(P,Q,T)` is appended as a decimal record with an FNV-1a
   integrity field and fsynced before the next starts; SIGINT/
   SIGTERM set a flag polled between chunks and exit 3 with the
   checkpoint intact; loaded chunks are skipped on resume;
   corrupt/mismatched checkpoints are refused), and `--algorithm
   agm` (Gauss–Legendre, algorithmically independent of the
   Chudnovsky fixtures, matches them at 1k/10k in tests).
   WASM page: Cancel button (terminates the worker), stale-reply
   run ids, `crypto.subtle` failure no longer strands Copy,
   text-node chunk reveal instead of quadratic `textContent +=`,
   worker validates the module (SIMD) and does not cache a
   rejected load forever.
6. **CI**: rug now installs `libgmp-dev` and is clippy+tested;
   malachite-only feature set is clippy-checked separately; wasm
   job runs the full `build.sh` + Node smoke test, not just
   `cargo check`. Building with no backend feature is now a
   `compile_error!` instead of vacuously-green tests, and the
   per-backend contract tests are feature-gated so they cannot
   pass with empty bodies (the old default test run reported
   `contract_rug ... ok` in a num-bigint-only build).

Latest same-session spot numbers (repeat-5 medians, this box):
1M malachite/4t 247 ms, rug/4t 293 ms, num-bigint/4t 2,155 ms;
1M malachite/8t 279 ms (4t ≈ 8t on this hyperthreaded i3, as
before). The sqrt+divide tail is still ~25% of the 4-thread
total at 1M for the fast backends; reciprocal/truncated division
for malachite/rug was *not* attempted — their divisions are
already FFT-class, and the remaining mul+div floor is small
next to the variance.
