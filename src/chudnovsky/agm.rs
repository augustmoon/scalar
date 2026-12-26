//! Gauss–Legendre (AGM) computation of pi — an algorithmically
//! independent cross-check for the Chudnovsky path.
//!
//! The fixture generator and the main algorithm share the same
//! Chudnovsky formulas, so agreement between them validates the
//! implementation but not the formulas. AGM iterates a completely
//! different recurrence (arithmetic-geometric mean), so agreement
//! between the two paths here is stronger evidence. AGM is slower
//! (a full-size square root per iteration, ~log2(bits) iterations),
//! so it is exposed for verification sizes, not as the fast path.
//!
//! Fixed-point representation: a value `v` is stored as the integer
//! `v * 10^total` where `total = digits + GUARD_DIGITS`. With
//! `a`/`b`/`t` in that representation:
//!   a' = (a + b) / 2
//!   b' = sqrt(a * b)            (scaled: isqrt(a_s * b_s))
//!   t' = t - p * (a - a')^2     (the square term scaled by 1/10^total)
//!   p  = 2p
//! and once `a == b`, `pi = (a + b)^2 / (4t)` (in scaled integer
//! terms: `(a_s + b_s)^2 / (4 * t_s)`).

use super::{decimal_string_parallel, Timings, GUARD_DIGITS};
use crate::backend::{sqrt_fast, BigIntBackend};
use std::time::Instant;

/// Compute pi to `digits` digits after the point via AGM, single
/// threaded. `on_progress`, when given, receives a coarse fraction
/// (iteration count over an estimated total; AGM reaches full
/// precision quadratically, so this is indicative, not exact).
pub fn compute_pi_agm<B: BigIntBackend>(
    digits: usize,
    on_progress: Option<&(dyn Fn(f64) + Sync)>,
) -> (String, Timings)
where
    B::Int: Send,
{
    let started = Instant::now();
    if digits == 0 {
        return ("3".to_string(), Timings::default());
    }
    let total = digits + GUARD_DIGITS;
    let scale = B::pow10(total);
    let two = B::from_u64(2);
    let four = B::from_u64(4);

    // a_0 = 1, b_0 = 1/sqrt(2), t_0 = 1/4, p_0 = 1 (all scaled).
    let mut a = scale.clone();
    let scale_sq = B::mul(&scale, &scale);
    let mut two_scale_sq = scale_sq.clone();
    B::mul_u64_inplace(&mut two_scale_sq, 2);
    let root2_scaled = sqrt_fast::<B>(&two_scale_sq); // floor(sqrt(2) * 10^total)
    let mut b = B::div(&root2_scaled, &two);
    let mut t = B::div(&scale, &four);
    let mut p: u64 = 1;

    let est_iters = ((total as f64) * std::f64::consts::LOG2_10).ceil() as u64 + 8;
    for iter in 0..1000u64 {
        let a_new = B::div(&B::add(&a, &b), &two);
        let diff = B::sub(&a, &a_new); // a - a' >= 0
        let b_new = sqrt_fast::<B>(&B::mul(&a, &b));
        // t -= p * diff^2 / 10^total
        let diff_sq = B::div(&B::mul(&diff, &diff), &scale);
        let correction = B::mul(&diff_sq, &B::from_u64(p));
        t = B::sub(&t, &correction);
        a = a_new;
        b = b_new;
        p = p.saturating_mul(2);
        if let Some(cb) = on_progress {
            cb(((iter + 1) as f64 / est_iters as f64).min(1.0));
        }
        if B::cmp(&a, &b) == std::cmp::Ordering::Equal {
            break;
        }
    }

    // pi_scaled = (a_s + b_s)^2 / (4 * t_s)
    let sum = B::add(&a, &b);
    let numerator = B::mul(&sum, &sum);
    let mut denom = t.clone();
    B::mul_u64_inplace(&mut denom, 4);
    let pi_scaled = B::div(&numerator, &denom);
    let pi_digits = B::div(&pi_scaled, &B::pow10(GUARD_DIGITS));
    let s = decimal_string_parallel::<B>(pi_digits, digits + 1, None);
    let s = if s.len() < digits + 1 {
        format!("{}{}", "0".repeat(digits + 1 - s.len()), s)
    } else {
        s
    };
    assert_eq!(s.len(), digits + 1, "internal error: pi digit length");
    let timings = Timings {
        binary_splitting: started.elapsed(),
        ..Default::default()
    };
    if let Some(cb) = on_progress {
        cb(1.0);
    }
    (s, timings)
}

#[cfg(test)]
mod tests {
    use super::*;

    const PI_1000: &str = include_str!("../../fixtures/pi_1000.txt");

    #[cfg(feature = "num-bigint")]
    fn fixture(digits: usize) -> String {
        std::fs::read_to_string(format!("fixtures/pi_{digits}.txt"))
            .unwrap()
            .trim()
            .to_string()
    }

    #[cfg(feature = "num-bigint")]
    #[test]
    fn agm_small_digits() {
        assert_eq!(
            compute_pi_agm::<crate::backend::num_bigint_backend::NumBigIntBackend>(0, None).0,
            "3"
        );
        let s = compute_pi_agm::<crate::backend::num_bigint_backend::NumBigIntBackend>(10, None).0;
        assert!(s.starts_with("31415926535"), "{s}");
    }

    #[test]
    fn agm_matches_chudnovsky_fixtures() {
        #[cfg(feature = "num-bigint")]
        {
            use crate::backend::num_bigint_backend::NumBigIntBackend as B;
            assert_eq!(compute_pi_agm::<B>(1000, None).0, PI_1000.trim());
            assert_eq!(compute_pi_agm::<B>(10000, None).0, fixture(10000));
        }
        #[cfg(feature = "malachite")]
        {
            use crate::backend::malachite_backend::MalachiteBackend as B;
            assert_eq!(compute_pi_agm::<B>(1000, None).0, PI_1000.trim());
        }
        #[cfg(feature = "rug")]
        {
            use crate::backend::rug_backend::RugBackend as B;
            assert_eq!(compute_pi_agm::<B>(1000, None).0, PI_1000.trim());
        }
    }
}
