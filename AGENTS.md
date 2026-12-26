# AGENTS.md

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/agents-white.svg">
    <img src="assets/agents.svg" alt="agents" width="300">
  </picture>
</p>

Scalar computes pi to millions of digits (Chudnovsky + binary
splitting) on a swappable bigint backend. Documentation lives
next to the code: every code folder has a README — start there
before editing that folder (`src/backend/README.md`,
`src/chudnovsky/README.md`, `src/cli/README.md`,
`bench/README.md`, `fixtures/README.md`, `tests/README.md`,
`wasm/README.md`, `wasm/src/README.md`). The root `README.md`
is a deliberately minimal map.

## Layout

- `src/lib.rs` / `src/main.rs` — crate root + binary entry point
- `src/backend/` — `BigIntBackend` trait + num-bigint / rug / malachite adapters
- `src/chudnovsky/` — algorithm (binary splitting, parallelism, checkpointing; `agm.rs` cross-check)
- `src/cli/` — `scalar` binary: parsing, modes, exit codes
- `bench/` — harness (`bench.rs`, `run.sh`) + dated log `RESULTS.md`
- `fixtures/` — independent Python reference digits (never hand-edit `pi_*.txt`)
- `tests/` — end-to-end tests of the built binaries
- `wasm/` — demo page/worker/build + Node smoke test; `wasm/src/` is the FFI
- Generated, gitignored: `target/`, `wasm/target/`, `wasm/dist/`

## Build & verify (run before committing)

```sh
cargo fmt --all --check
cargo fmt --manifest-path wasm/Cargo.toml --check
cargo clippy --locked --all-targets --features rug,malachite -- -D warnings
cargo clippy --locked --all-targets --no-default-features --features malachite -- -D warnings
cargo test --locked --release --features rug,malachite
cargo test --locked --release --features rug,malachite -- --ignored   # 100k/1M gates
./wasm/build.sh && node wasm/smoke.mjs   # wasm must still build + pass (bun/deno run the smoke script too)
```

Notes:

- Backends are Cargo features: `num-bigint` (default, baseline),
  `malachite` (fastest, pure Rust), `rug` (GMP; needs `libgmp-dev`
  or `m4`+`gcc`). Building with **no** backend feature is a
  deliberate `compile_error!`. Touching the trait means touching
  every adapter + the contract tests (feature-gated wrappers in
  `src/backend/mod.rs`).
- Two lockfiles, both committed: root `Cargo.lock` and
  `wasm/Cargo.lock`. Update both when dependencies change;
  CI and `wasm/build.sh` build `--locked`.
- wasm32 constraints: no threads, no `Instant` (timers no-op),
  rayon/sha2/libc are native-only deps behind cfg. Anything in
  `src/` must still compile for wasm32 — check with the wasm
  build above when you touch `cli/` or `chudnovsky/`.
- Keep the algorithm backend-generic: no backend-specific code
  in `chudnovsky/` except through trait surface (e.g. the
  `USE_NEWTON_SQRT` opt-in). New dependencies need a reason;
  prefer cfg-gating native-only ones.
- LGPL caution: malachite/rug are LGPL-3.0 (see
  `src/backend/README.md`). Don't make them default dependencies.

## Correctness rules (non-negotiable)

- A failing correctness test blocks all optimization work.
- Every compiled backend must produce identical output on every
  fixture (`fixtures/pi_*.txt`, generated independently in
  Python). The bench harness refuses to print timings when
  backends disagree — keep it that way.
- Regenerate fixtures only via `fixtures/generate_reference.py`;
  never edit digit files by hand.

## Performance work

- One optimization per commit. Before/after numbers from
  **interleaved** runs at `--repeat 5` (single runs vary ±30%
  with CPU frequency scaling), on the same machine/binary,
  recorded in `bench/RESULTS.md` (dated entry or `./bench/run.sh`).
- Never quote numbers across machines, and say so in the log
  entry. If a change shows no measurable gain, record that
  honestly instead of keeping it on hope.
- Timings exclude printing; phases are binary splitting /
  sqrt+divide (critical-path tail when the sqrt overlaps) /
  decimal conversion.

## Committing

Subject line starts with exactly one of:

- `chore: ` — small non-code tasks (docs, CI, repo files)
- `feat: ` — adding a feature
- `improv: ` — improving an existing thing (optimizations,
  refactors, UX polish)
- `fix: ` — fixing a bug (applies to PRs as well)

Rules:

- One logical change per commit; don't bundle unrelated fixes.
- `improv:` commits that touch performance must include the
  before/after measurements (interleaved, repeat ≥5) in the
  commit body and a `bench/RESULTS.md` entry.
- `fix:` commits state the symptom and the root cause in the body.
- Keep the verify checklist above green before committing
  (fmt + clippy + tests; wasm build/smoke when relevant).
- Don't commit generated output (`target/`, `wasm/dist/`,
  checkpoint files, ad-hoc pi text dumps).
