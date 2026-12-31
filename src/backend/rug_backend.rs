//! rug adapter (LGPL-3.0, GMP): FFT multiplication and fast base
//! conversion. Needs a C toolchain (system GMP headers or m4+gcc
//! for the bundled GMP). Ops end in `.complete()` — rug arithmetic
//! on references is lazy.

use super::BigIntBackend;
use rug::ops::Pow;
use rug::{Complete, Integer};

pub struct RugBackend;

impl BigIntBackend for RugBackend {
    type Int = Integer;

    fn name() -> &'static str {
        "rug"
    }
    fn zero() -> Self::Int {
        Integer::from(0)
    }
    fn one() -> Self::Int {
        Integer::from(1)
    }
    fn from_u64(n: u64) -> Self::Int {
        Integer::from(n)
    }
    fn from_u128(n: u128) -> Self::Int {
        Integer::from(n)
    }
    fn from_i128(n: i128) -> Self::Int {
        Integer::from(n)
    }
    fn add(a: &Self::Int, b: &Self::Int) -> Self::Int {
        (a + b).complete()
    }
    fn sub(a: &Self::Int, b: &Self::Int) -> Self::Int {
        (a - b).complete()
    }
    fn mul(a: &Self::Int, b: &Self::Int) -> Self::Int {
        (a * b).complete()
    }
    fn neg(a: &Self::Int) -> Self::Int {
        (-a).complete()
    }
    fn mul_assign(a: &mut Self::Int, b: &Self::Int) {
        *a *= b;
    }
    fn add_assign(a: &mut Self::Int, b: &Self::Int) {
        *a += b;
    }
    fn add_assign_one(a: &mut Self::Int) {
        *a += 1;
    }
    fn sub_assign_one(a: &mut Self::Int) {
        *a -= 1;
    }
    fn bit_len(a: &Self::Int) -> usize {
        a.significant_bits() as usize
    }
    fn from_decimal_str(s: &str) -> Result<Self::Int, String> {
        Integer::from_str_radix(s, 10).map_err(|e| e.to_string())
    }
    fn mul_u64_inplace(a: &mut Self::Int, m: u64) {
        *a *= m;
    }
    fn is_zero(a: &Self::Int) -> bool {
        a.is_zero()
    }
    fn sqrt(a: &Self::Int) -> Self::Int {
        a.sqrt_ref().complete()
    }
    fn div(a: &Self::Int, b: &Self::Int) -> Self::Int {
        // rug's `/` for Integer is GMP truncating division.
        (a / b).complete()
    }
    fn divmod(a: &Self::Int, b: &Self::Int) -> (Self::Int, Self::Int) {
        // GMP `mpz_tdiv_qr`: truncating quotient and remainder whose
        // sign follows the dividend — exactly the trait contract.
        a.div_rem_ref(b).complete()
    }
    fn pow10(n: usize) -> Self::Int {
        Integer::from(10).pow(n as u32)
    }
    fn to_decimal_string(a: &Self::Int) -> String {
        a.to_string_radix(10)
    }
}
