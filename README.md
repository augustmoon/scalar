# scalar

Pi to millions of digits, fast. Chudnovsky with binary splitting
on a swappable bigint backend. The algorithm, the abstraction,
the CLI, the benchmarks, and a wasm demo — small enough to read
in an afternoon.

## Build

    cargo build --release                             # baseline, pure Rust
    cargo build --release --features rug              # GMP, needs a C toolchain
    cargo build --release --features malachite        # pure Rust, fastest
    cargo build --release --features rug,malachite    # all backends

`rug` needs system GMP headers or `m4` + `gcc` (bundled GMP).
Without either, use malachite. It needs no C at all.

    ./wasm/build.sh    # then serve wasm/dist/

## Run

    cargo run --release --features rug -- 1000000

Prints `3.<digits> time_ms=<elapsed>`. 1M digits take about
0.4–0.5 s single-threaded (malachite on the author's i3-10100).
Numbers and methodology: [bench/README.md](bench/README.md).

## Backends

One choice: which bigint library is compiled in.

- `num-bigint` — default. Pure Rust, no FFT, slow at very
  large counts. MIT/Apache-2.0.
- `rug` — GMP. Fast. LGPL-3.0.
- `malachite` — pure Rust with fast multiplication. Fastest
  measured; the wasm candidate. LGPL-3.0.

Details and licence notes: [src/backend/README.md](src/backend/README.md).

## Code map

Documentation lives next to the code it describes.

    src/            library and binary entry points, feature flags
    src/backend/    the BigIntBackend trait and its adapters
    src/chudnovsky/ the algorithm: binary splitting, checkpointing, AGM check
    src/cli/        flags, output modes, verify mode, exit codes
    bench/          benchmark harness and results
    fixtures/       reference digits from an independent Python implementation
    tests/          end-to-end tests of the built binaries
    wasm/           demo page, worker, build script, smoke test
    wasm/src/       hand-rolled WASM FFI, no wasm-bindgen

Agents: read [AGENTS.md](AGENTS.md) first.

## License

Scalar's own code is MIT (`LICENSE`). The `rug` and `malachite`
backends link LGPL-3.0 libraries — check terms before
redistributing a linked build.
