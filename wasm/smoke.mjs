// Node smoke test for the built WASM demo module: instantiate
// wasm/dist/scalar_wasm.wasm (built by ./wasm/build.sh), compute
// pi at 1k and 100k digits through the hand-rolled FFI, and compare
// digit-for-digit against the independent Python fixtures.
// Usage: node wasm/smoke.mjs   (exit 1 on any mismatch)
//
// This exists because the manual Node check recorded in
// bench/RESULTS.md (2026-12-09, 2026-12-12) was exactly the kind of
// verification that silently rot when it lives in shell history
// instead of CI.

import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const here = dirname(fileURLToPath(import.meta.url));
const root = join(here, "..");

const bytes = readFileSync(join(here, "dist", "scalar_wasm.wasm"));
if (!WebAssembly.validate(bytes)) {
  console.error("FAIL: scalar_wasm.wasm fails validation (SIMD128/bulk-memory required)");
  process.exit(1);
}
const { instance } = await WebAssembly.instantiate(bytes, {});
const { scalar_pi_digits, scalar_pi_free, memory } = instance.exports;

function piDigits(decimals) {
  const ptr = scalar_pi_digits(decimals);
  if (!ptr) throw new Error("scalar_pi_digits returned null");
  const view = new DataView(memory.buffer);
  const len = view.getUint32(ptr, true);
  const text = new TextDecoder().decode(new Uint8Array(memory.buffer, ptr + 4, len));
  scalar_pi_free(ptr);
  return text;
}

let failed = false;
for (const decimals of [1000, 100000]) {
  const started = performance.now();
  const got = piDigits(decimals);
  const ms = (performance.now() - started).toFixed(0);
  const expected = readFileSync(join(root, "fixtures", `pi_${decimals}.txt`), "utf8").trim();
  const ok = got === expected;
  console.log(`${decimals} digits: ${ok ? "PASS" : "FAIL"} (${ms} ms, ${got.length} chars)`);
  if (!ok) failed = true;
}
process.exit(failed ? 1 : 0);
