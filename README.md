# [scalar]

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/wordmark-white.svg">
    <img src="assets/wordmark.svg" alt="scalar" width="177">
  </picture>
</p>

Scalar computes pi to millions of decimal digits in about a second,
using the Chudnovsky series with binary splitting on top of a proven
big-integer library. Scalar itself is the algorithm, a thin backend
abstraction, a CLI, a benchmark harness and a WebAssembly demo —
small enough to read in an afternoon. Documentation lives next to
the code it describes; start from the map below.

```sh
cargo run --release --features rug -- 1000000   # 1M digits after the point
```

Prints `3.<one million digits> time_ms=<elapsed>`. Headline:
**1M digits in ~0.4–0.5 s single-threaded** (malachite, author's
i3-10100) — see [bench/README.md](bench/README.md) for the full
table, methodology, and honest losers.

## Build

| You want | Command |
|---|---|
| Baseline (pure Rust, always works) | `cargo build --release` |
| Fast native (GMP via rug) | `cargo build --release --features rug` |
| Pure-Rust fast (malachite) | `cargo build --release --features malachite` |
| All backends (bench/CLI can switch at runtime) | `cargo build --release --features rug,malachite` |
| WebAssembly demo | `./wasm/build.sh` then serve `wasm/dist/` |

`rug` needs a C toolchain: system GMP headers (`gmp-devel` /
`libgmp-dev`) **or** `m4` + `gcc` (bundled GMP source). Without
either, use malachite — no C build at all.

## Explore the code

| Folder | What's there |
|---|---|
| [src/](src/README.md) | Crate root: library entry points, feature flags, status |
| [src/backend/](src/backend/README.md) | The `BigIntBackend` trait + num-bigint / rug / malachite adapters, licence notes |
| [src/chudnovsky/](src/chudnovsky/README.md) | The algorithm: binary splitting, parallelism, checkpointing, AGM cross-check |
| [src/cli/](src/cli/README.md) | The `scalar` binary: every flag, `verify` mode, exit codes |
| [bench/](bench/README.md) | Benchmark harness, performance table & methodology (log in `RESULTS.md`) |
| [fixtures/](fixtures/README.md) | Independent Python-generated reference digits + checksums |
| [tests/](tests/README.md) | End-to-end tests of the built binaries |
| [wasm/](wasm/README.md) | WebAssembly demo page, worker, build script, Node smoke test |
| [wasm/src/](wasm/src/README.md) | The hand-rolled WASM FFI (no wasm-bindgen) |

Agents working in this repo: read [AGENTS.md](AGENTS.md) first
(build/test commands, correctness rules, commit conventions).

## License

Scalar's own source is MIT (see `LICENSE`). The optional `rug` and `malachite` backends link
LGPL-3.0 libraries, check terms before redistributing a linked
build; details in [src/backend/README.md](src/backend/README.md).
