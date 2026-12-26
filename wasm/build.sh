#!/usr/bin/env bash
# Build the WebAssembly demo into wasm/dist/ (M4 in the build spec).
#   ./wasm/build.sh
#   python3 -m http.server --directory wasm/dist 8000
#   # open http://localhost:8000
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"

# Install the target loudly when rustup is available (the old
# `|| true` masking turned a missing target into a cryptic cargo
# error). CI installs the toolchain (incl. this target) via
# dtolnay/rust-toolchain, where `rustup` may not be on PATH —
# there the cargo build below still fails loudly if it's missing.
if command -v rustup >/dev/null 2>&1; then
  rustup target add wasm32-unknown-unknown
fi
# SIMD128 (auto-vectorised limb/FFT loops; malachite's AVX2 kernels are
# x86-only, so this is the Wasm counterpart) and bulk-memory
# (memory.copy/fill for the large limb-array moves in FFT scratch).
# Both are supported by every modern browser engine and Node >= 16.
# --locked: build exactly the committed wasm/Cargo.lock.
RUSTFLAGS="-C target-feature=+simd128,+bulk-memory" \
  cargo build --locked --release --target wasm32-unknown-unknown --manifest-path "$here/Cargo.toml"

mkdir -p "$here/dist"
target_dir="${CARGO_TARGET_DIR:-$here/target}"
cp "$target_dir/wasm32-unknown-unknown/release/scalar_wasm.wasm" "$here/dist/scalar_wasm.wasm"
cp "$here/index.html" "$here/main.js" "$here/worker.js" "$here/dist/"

echo "Built wasm/dist/. Serve it with:"
echo "  python3 -m http.server --directory $here/dist 8000"
