//! Machin — pi to millions of decimal digits, fast and correct.
//!
//! Chudnovsky + binary splitting against [`backend::BigIntBackend`],
//! with num-bigint (default), malachite, and rug/GMP adapters. See
//! the repository README for measurements and licence notes.

#[cfg(not(any(feature = "num-bigint", feature = "rug", feature = "malachite")))]
compile_error!(
    "machin needs at least one bigint backend: enable one of \
     the `num-bigint` (default), `rug`, or `malachite` features"
);

pub mod backend;
pub mod chudnovsky;
pub mod cli;
