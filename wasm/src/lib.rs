//! WebAssembly entry points for the Machin demo page. Hand-rolled
//! ABI, no wasm-bindgen: `machin_digits(decimals)` returns a leaked
//! buffer `[len: u32 LE]["3" + digits][0]`; `machin_free(ptr)`
//! releases it. One all-or-nothing pass — the page computes in a
//! worker, then streams the digits into view.

use machin::backend::malachite_backend::MalachiteBackend;
use machin::chudnovsky::compute_pi_timed;

/// Compute pi digits. See the module docs for the buffer layout.
#[no_mangle]
pub extern "C" fn machin_digits(decimals: u32) -> *mut u8 {
    let (digits, _timings) = compute_pi_timed::<MalachiteBackend>(decimals as usize, 1);
    let bytes = digits.into_bytes();
    let mut buffer = Vec::with_capacity(4 + bytes.len() + 1);
    buffer.extend_from_slice(&(bytes.len() as u32).to_le_bytes());
    buffer.extend_from_slice(&bytes);
    buffer.push(0);
    Box::leak(buffer.into_boxed_slice()).as_mut_ptr()
}

/// Release a buffer returned by [`machin_digits`].
#[no_mangle]
pub unsafe extern "C" fn machin_free(ptr: *mut u8) {
    if ptr.is_null() {
        return;
    }
    let len = u32::from_le_bytes(std::ptr::read(ptr as *const [u8; 4])) as usize;
    let slice = std::slice::from_raw_parts_mut(ptr, 4 + len + 1);
    drop(Box::from_raw(slice as *mut [u8]));
}
