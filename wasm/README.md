# /wasm/

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../assets/readme-white.svg">
    <img src="../assets/readme.svg" alt="readme" width="300">
  </picture>
</p>

A tiny page that computes pi in the browser: pick a digit count,
watch the live timer while a Web Worker runs the WASM build,
then the digits appear with a SHA-256 you can check against
`fixtures/checksums.sha256`. Binary splitting is all-or-nothing
(no digit is final until the sqrt/divide at the end), so the
digits are revealed progressively *after* the computation — the
page says so plainly.

## Build & serve

```sh
./wasm/build.sh        # -> wasm/dist/ (scalar_wasm.wasm + page files)
python3 -m http.server --directory wasm/dist 8000
node wasm/smoke.mjs    # headless check: 1k + 100k digits vs fixtures
```

`build.sh` compiles the malachite-only crate in `src/` to
`wasm32-unknown-unknown` with `--locked` (against `Cargo.lock`
here) and `-C target-feature=+simd128,+bulk-memory` — malachite's
AVX2 kernels are x86-only, so SIMD128 is the Wasm counterpart;
both features are in every modern browser engine and Node ≥ 16.
The worker validates the module before instantiating so an
older engine gets an actionable error. `smoke.mjs` (Node, CI)
instantiates `dist/scalar_wasm.wasm` directly, calls the FFI at
1k and 100k digits, and compares against the Python fixtures.

## Files

| File | Role |
|---|---|
| `src/lib.rs` | The FFI surface — see [src/README.md](src/README.md) |
| `index.html` | Page shell: digit input, Compute/Cancel/Copy, timer, output |
| `main.js` | Page controller: worker lifecycle (Cancel = terminate + respawn), live timer, chunked text-node reveal, SHA-256 (with secure-context fallback that never strands the Copy button) |
| `worker.js` | Loads/instantiates the module (caching successes, not failures), computes, posts digits + elapsed + run id back. A stale run id (cancelled run) is ignored by the page. |
| `smoke.mjs` | Node verification against `../fixtures/` |
| `build.sh` | Build + assemble `dist/` (honours `CARGO_TARGET_DIR`) |
| `Cargo.toml` / `Cargo.lock` | Separate crate (own lockfile) depending on `scalar_pi` with default-features off + `malachite` only |

## Platform notes

The compute runs on the malachite backend, single-threaded:
wasm32 has no threads, no `Instant` clock (phase timers are
no-ops; the page times in JS), and no signal handlers — the
sequential paths in `../src/chudnovsky/` are what execute.
Expect roughly an order of magnitude slower than native
(100k digits ≈ 0.6–0.9 s in the smoke test vs ~23 ms native).

Licence caution: this build links malachite (LGPL-3.0) — see
[../src/backend/README.md](../src/backend/README.md) before
redistributing it.
