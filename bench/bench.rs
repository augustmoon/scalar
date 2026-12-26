//! Repeatable benchmark harness (M0/M2 in the build spec).
//!
//! Runs the *same* Chudnovsky code on every compiled-in backend at
//! each requested digit count, verifies that all backends (and the
//! independent Python fixture, when present) agree digit-for-digit,
//! and prints a Markdown table with per-phase timings.
//!
//! Usage:
//!   cargo run --release --features rug,malachite --bin bench -- \
//!       [--digits 1000,10000,100000,1000000] [--threads 1] [--repeat 3]
//!
//! A failing verification exits non-zero and blocks the table, per the
//! spec's correctness rules. Results are recorded in bench/RESULTS.md.
//! Argument errors (missing values, `--repeat 0`, `--threads 0`) are
//! usage errors (exit 2), never panics.

use scalar_pi::cli::{compute, take_flag_value};
use std::io::Write;
use std::time::{Duration, Instant};

fn median(mut v: Vec<Duration>) -> Duration {
    v.sort();
    let n = v.len();
    if n == 0 {
        return Duration::ZERO;
    }
    if n % 2 == 1 {
        v[n / 2]
    } else {
        (v[n / 2 - 1] + v[n / 2]) / 2
    }
}

fn fixture_path(digits: usize) -> std::path::PathBuf {
    std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("fixtures")
        .join(format!("pi_{digits}.txt"))
}

fn usage() -> &'static str {
    "usage: bench [--digits 1000,10000,...] [--backends rug,malachite,num-bigint] [--threads N] [--repeat N]"
}

/// One table line to locked stdout; a broken pipe (`| head`)
/// exits 0 quietly instead of panicking mid-table.
fn out_line(out: &mut impl Write, line: &str) {
    if let Err(e) = writeln!(out, "{line}") {
        if e.kind() == std::io::ErrorKind::BrokenPipe {
            std::process::exit(0);
        }
        eprintln!("bench: writing stdout: {e}");
        std::process::exit(1);
    }
}

fn usage_error(msg: &str) -> ! {
    eprintln!("{msg}\n{}", usage());
    std::process::exit(2);
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    let mut sizes: Vec<usize> = vec![1000, 10000, 100000, 1000000];
    let mut backends: Vec<String> = scalar_pi::backend::available_backends()
        .iter()
        .map(|s| s.to_string())
        .collect();
    let mut threads: usize = 1;
    // Median of 5 by default: single runs on frequency-scaling CPUs
    // vary by ±30% (see bench/RESULTS.md), which swamps the few-percent
    // effects most optimizations target. Pass --repeat 1 for a quick
    // smoke number.
    let mut repeat: usize = 5;

    let stdout = std::io::stdout();
    let mut out = stdout.lock();
    let mut i = 1usize;
    while i < args.len() {
        let token = args[i].clone();
        let flag = match token.find('=') {
            Some(eq) if token.starts_with("--") => &token[..eq],
            _ => token.as_str(),
        };
        let parse_list = |v: &str| -> Vec<String> { v.split(',').map(str::to_string).collect() };
        match flag {
            "--help" | "-h" => {
                out_line(&mut out, usage());
                return;
            }
            "--digits" => {
                let v = match take_flag_value(&args, &mut i, &token, "--digits") {
                    Ok(v) => v,
                    Err(e) => usage_error(&e),
                };
                sizes = parse_list(&v)
                    .iter()
                    .map(|s| {
                        s.parse()
                            .unwrap_or_else(|_| usage_error("--digits values must be numbers"))
                    })
                    .collect();
            }
            "--backends" => {
                let v = match take_flag_value(&args, &mut i, &token, "--backends") {
                    Ok(v) => v,
                    Err(e) => usage_error(&e),
                };
                backends = parse_list(&v);
            }
            "--threads" => {
                let v = match take_flag_value(&args, &mut i, &token, "--threads") {
                    Ok(v) => v,
                    Err(e) => usage_error(&e),
                };
                threads = v
                    .parse()
                    .unwrap_or_else(|_| usage_error("--threads must be a number"));
                if threads == 0 {
                    usage_error("--threads must be >= 1");
                }
            }
            "--repeat" => {
                let v = match take_flag_value(&args, &mut i, &token, "--repeat") {
                    Ok(v) => v,
                    Err(e) => usage_error(&e),
                };
                repeat = v
                    .parse()
                    .unwrap_or_else(|_| usage_error("--repeat must be a number"));
                if repeat == 0 {
                    usage_error("--repeat must be >= 1");
                }
            }
            other => usage_error(&format!("unknown argument {other}")),
        }
        i += 1;
    }
    let threads = scalar_pi::chudnovsky::clamp_threads(threads);

    out_line(&mut out, "| digits | backend | threads | median total (ms) | binary splitting (ms) | sqrt+divide (ms) | decimal conversion (ms) | verified |");
    out_line(&mut out, "|---:|---|---:|---:|---:|---:|---:|:---:|");

    let mut all_ok = true;
    for &digits in &sizes {
        let fixture = std::fs::read_to_string(fixture_path(digits))
            .ok()
            .map(|s| s.trim().to_string());
        let mut reference: Option<String> = fixture.clone();
        for backend in &backends {
            let mut totals = Vec::new();
            let mut bs_v = Vec::new();
            let mut sd_v = Vec::new();
            let mut dc_v = Vec::new();
            let mut result: Option<String> = None;
            let mut unavailable = false;
            for _ in 0..repeat {
                let start = Instant::now();
                match compute(digits, Some(backend), threads) {
                    Ok((s, timings, _)) => {
                        totals.push(start.elapsed());
                        bs_v.push(timings.binary_splitting);
                        sd_v.push(timings.sqrt_and_divide);
                        dc_v.push(timings.decimal_conversion);
                        result = Some(s);
                    }
                    Err(e) => {
                        eprintln!("skipping backend {backend} at {digits} digits: {e}");
                        unavailable = true;
                        break;
                    }
                }
            }
            if unavailable {
                continue;
            }
            let result = result.expect("repeat >= 1 checked above");
            // With a fixture, every backend is checked against independent
            // digits. Without one, the first backend becomes the baseline
            // and the rest are checked against it; the baseline row itself
            // is not independently verified, so it must not say "yes".
            let verified = match &reference {
                None => {
                    reference = Some(result.clone());
                    None
                }
                Some(r) => Some(*r == result),
            };
            if verified == Some(false) {
                all_ok = false;
            }
            out_line(
                &mut out,
                &format!(
                    "| {} | {} | {} | {} | {} | {} | {} | {} |",
                    digits,
                    backend,
                    threads,
                    median(totals).as_millis(),
                    median(bs_v).as_millis(),
                    median(sd_v).as_millis(),
                    median(dc_v).as_millis(),
                    match verified {
                        Some(true) => "yes",
                        Some(false) => "NO",
                        None => "baseline",
                    },
                ),
            );
        }
    }
    if !all_ok {
        eprintln!("FAIL: backend outputs disagree (see table)");
        std::process::exit(1);
    }
}
