//! Scalar — pi to millions of decimal digits, fast and provably
//! correct.
//!
//! Chudnovsky + binary splitting written once against the
//! [`backend::BigIntBackend`] trait, with num-bigint (pure-Rust
//! baseline, default), malachite (fastest measured, pure Rust), and
//! rug/GMP adapters. See the repository README for measurements,
//! correctness methodology (independent Python fixtures, external
//! 1M-digit diff), and licence notes for the LGPL backends.
//!
//! * [`chudnovsky`] — the algorithm (binary splitting, parallel
//!   tree, checkpointed chunked schedule, AGM cross-check).
//! * [`backend`] — the swappable bigint abstraction.
//! * [`cli`] — argument parsing, modes (`--output`, `--round`,
//!   `--sha256`, `verify`, …), and the `scalar` binary entry point.

#[cfg(not(any(feature = "num-bigint", feature = "rug", feature = "malachite")))]
compile_error!(
    "scalar_pi needs at least one bigint backend: enable one of \
     the `num-bigint` (default), `rug`, or `malachite` features"
);

pub mod backend;
pub mod chudnovsky;
pub mod cli;
