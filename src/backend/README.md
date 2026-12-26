# /src/backend/

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../../assets/readme-white.svg">
    <img src="../../assets/readme.svg" alt="readme" width="300">
  </picture>
</p>

The algorithm in `../chudnovsky/` is written once against the
`BigIntBackend` trait in `mod.rs`; each adapter is a sibling file.
Swapping the library never touches the algorithm — that is the
whole point, and the bench harness proves all adapters agree
digit-for-digit before printing timings.

## The trait (`mod.rs`)

Operations the algorithm needs, and nothing else: add/sub/mul/neg
(with in-place and single-limb variants used at the leaves of the
binary-splitting tree), floor `sqrt`, truncating `div`/`divmod`,
exact `pow10`, decimal conversion both ways, `bit_len`, shifts,
and three-way compare. Contracts every adapter must honour
(all pinned by the per-backend contract tests in `mod.rs`):

- `div`/`divmod` truncate toward zero (adapters whose primitive
  floors — num-integer's `div_rem` — adjust; GMP `tdiv_qr` is
  already truncating).
- `sqrt` is the floor square root of a non-negative.
- `pow10(n)` is exact (exponentiation by squaring or backend pow,
  never a loop of ×10).
- `to_decimal_string` is exact, unseparated; `from_decimal_str`
  is its inverse (native parser per backend; the trait default is
  a slow digit fold used only as a fallback).
- `Int: Clone + Send + Sync + Ord` — `Send`/`Sync` so subtrees
  and combine multiplies can run on pool workers.

Two trait-level algorithms live here too: `sqrt_newton` — a
generic precision-doubling Newton (Heron) square root using only
mul/div/shift (port of the v1 C++ reciprocal-Newton work) — and
`sqrt_fast`, which dispatches to it only for backends whose
native sqrt is the bottleneck (`USE_NEWTON_SQRT`; currently
num-bigint only, ~4× faster than its native sqrt at 1M digits —
see [../../bench/README.md](../../bench/README.md)). The
`sqrt_newton == sqrt` identity is contract-tested on every
backend, including inputs above the recursion threshold.

## Adapters

| File | Backend | Licence | Pure Rust | Role |
|---|---|---|---|---|
| `num_bigint_backend.rs` | num-bigint | MIT or Apache-2.0 | Yes | Baseline. No FFT multiplication — correct everywhere, ~7× slower at 1M digits. Native decimal conversion is quadratic, so the adapter overrides it with a cached-power divide-and-conquer conversion; also opts into `sqrt_newton`. |
| `malachite_backend.rs` | malachite (`malachite-bigint`) | LGPL-3.0 | Yes | Fastest in every measurement; the WebAssembly backend. Native subquadratic conversion. |
| `rug_backend.rs` | rug (GMP) | LGPL-3.0 | No (C build) | GMP FFT multiply + subquadratic conversion; measured slower than malachite here. Every op ends in `.complete()` (rug's lazy arithmetic). |

**Licence caution (LGPL):** shipping a *static* binary or a WASM
build that links malachite/rug brings LGPL obligations
(relinking/source availability). The default build and the test
suite's licence-clean path use only num-bigint (MIT/Apache-2.0);
check the terms before redistributing a linked build.

## Adding a backend

1. Add the dependency + feature in `Cargo.toml` (native-only deps
   belong in the `cfg(not(target_arch = "wasm32"))` tables).
2. New `foo_backend.rs` implementing `BigIntBackend`; register the
   module in `mod.rs` behind its feature.
3. Add it to `available_backends()` in preference order, to the
   CLI dispatch in `../cli/mod.rs`, and instantiate the contract
   suite (`contract::<FooBackend>()`) — the gated test wrappers in
   `mod.rs` show the pattern. Per-backend fixture tests in
   `../chudnovsky/mod.rs` follow the same cfg pattern.
4. If its native sqrt is weak at large sizes, set
   `USE_NEWTON_SQRT = true` and let the contract tests prove
   `sqrt_newton` agrees with it.
