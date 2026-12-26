# /wasm/src/

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../../assets/readme-white.svg">
    <img src="../../assets/readme.svg" alt="readme" width="300">
  </picture>
</p>

One file, `lib.rs`: a hand-rolled ABI (no wasm-bindgen) exporting
two C functions over the malachite-backed `compute_pi_timed`.
This is the entire contract between Rust and the JS in
`../worker.js` — keep both sides in sync.

## ABI

- `scalar_pi_digits(decimals: u32) -> *mut u8`
  Computes pi to `decimals` digits after the point (single
  thread) and returns a pointer to a leaked buffer laid out as
  `[len: u32 little-endian][digit bytes][0]`, where the digit
  bytes are `"3"` followed by `decimals` digits (no decimal
  point) — the same format as `fixtures/pi_<N>.txt` without the
  trailing newline.
- `scalar_pi_free(ptr: *mut u8)`
  Releases a buffer from `scalar_pi_digits` (null is a no-op).

The caller must read the buffer only after the call returns
(the computation may have grown/detached memory), copy the
digits out, then call `scalar_pi_free`. There is no error
return path: a panic inside the compute traps (aborts) in
wasm32 — the worker surfaces that as an exception. The JS caps
requests at 1M digits; the FFI itself will happily attempt
whatever fits in memory.

## Why hand-rolled

The demo needs exactly one string in and one string out.
wasm-bindgen would add a dependency and a JS shim for no gain
at this surface; the 44-line adapter above is the whole glue.
If the ABI ever grows (progress callbacks, cancellation), that
trade-off should be revisited — progress in particular cannot
be reported from inside the synchronous call; it would need a
chunked, resumable FFI state machine.
