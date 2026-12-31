#!/usr/bin/env bash
# Build the WebAssembly demo into wasm/dist/, then serve that dir.
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"

# Install the target if rustup is available; cargo fails loudly otherwise.
if command -v rustup >/dev/null 2>&1; then
  rustup target add wasm32-unknown-unknown
fi
# SIMD128 + bulk-memory (supported by current browsers and Node >= 16).
RUSTFLAGS="-C target-feature=+simd128,+bulk-memory" \
  cargo build --locked --release --target wasm32-unknown-unknown --manifest-path "$here/Cargo.toml"

mkdir -p "$here/dist"
target_dir="${CARGO_TARGET_DIR:-$here/target}"
cp "$target_dir/wasm32-unknown-unknown/release/machin_wasm.wasm" "$here/dist/machin_wasm.wasm"
cp "$here/index.html" "$here/main.js" "$here/worker.js" "$here/dist/"

echo "Built wasm/dist/. Serve it with:"
echo "  python3 -m http.server --directory $here/dist 8000"
