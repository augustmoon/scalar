# /src/

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../assets/readme-white.svg">
    <img src="../assets/readme.svg" alt="readme" width="300">
  </picture>
</p>

The `scalar_pi` library + `scalar` binary. Two entry files and
three modules; each module folder has its own README with the
details — this file is the map.

| Path | Role |
|---|---|
| `lib.rs` | Crate root. Declares the three modules and refuses to compile with no backend feature enabled (a backend-less build previously passed tests vacuously). Crate-level docs live here. |
| `main.rs` | Thin binary entry point: calls `cli::main_from_args`. |
| `backend/` | BigInt abstraction + adapters → [backend/README.md](backend/README.md) |
| `chudnovsky/` | The pi algorithm, written once against the trait → [chudnovsky/README.md](chudnovsky/README.md) |
| `cli/` | Argument parsing, output modes, the binary's behaviour → [cli/README.md](cli/README.md) |

## Feature flags (the backend choice)

Exactly one dimension of variation: which bigint library is compiled
in. Features are additive and switchable at runtime via `--backend`
when several are compiled.

| Feature | Backend | Notes |
|---|---|---|
| `num-bigint` (default) | pure Rust, MIT/Apache-2.0 | Baseline; no FFT multiply. Slowest at 1M digits but dependency-light and licence-clean. |
| `malachite` | pure Rust, LGPL-3.0 | Fastest measured backend; also the WASM backend. |
| `rug` | GMP (C), LGPL-3.0 | Needs a C toolchain + system GMP headers or bundled-GMP build (`m4`+`gcc`). |

rayon (thread pool), sha2 and libc are native-only dependencies
(`cfg(not(target_arch = "wasm32"))` / Unix), so the wasm32 build
links none of them — see [cli/README.md](cli/README.md) and
[chudnovsky/README.md](chudnovsky/README.md) for what degrades there
(single-threaded, no `Instant` timers, no signal handlers).

## Tests

Unit tests live in each module (`#[cfg(test)]` at the bottom of the
module file) and are instantiated per compiled backend: the backend
contract suite, fixture cross-checks at 1k/10k digits, a
parallel-vs-sequential equivalence test, checkpoint resume/corruption
tests, and AGM-vs-Chudnovsky agreement. Heavy gates (100k/1M digits,
all backends) are `#[ignore]`d:

```sh
cargo test --release                                  # 1k + 10k + contract + e2e (tests/)
cargo test --release --features rug,malachite         # …, all three backends
cargo test --release --features rug,malachite -- --ignored   # + 100k & 1M gate
```

End-to-end tests of the built binaries live in [`../tests/`](../tests/README.md).
A failing correctness test blocks optimization work (see
[../fixtures/README.md](../fixtures/README.md)).

## Status against the build spec

- [x] **M0** Harness — CLI, bench runner, reference fixtures.
- [x] **M1** Correct on a library — Chudnovsky + binary splitting at
  1k/10k/100k/1M against independent fixtures.
- [x] **M2** Backend comparison — same code on every candidate;
  table in [../bench/README.md](../bench/README.md).
- [x] **M3** Parallelism — independent subtrees on multiple threads
  (measured in the bench log).
- [x] **M4** WebAssembly demo — worker-computed page with live timer.
- [~] **M5** Product layer — in progress: `--output` (atomic),
  `--digits-only`, `--round`, `--sha256`, `verify`, `--progress`,
  checkpoint/resume, AGM cross-check shipped 2026-12-26.
- [ ] Optional Scalar Core track (from-scratch bigint) — built
  pre-rewrite as the C++ v1 core (archived at `9223b30`, deleted by
  `2a9497c`); reviving it in Rust needs FFT multiplication to
  compete with malachite/GMP. Decision pending.
