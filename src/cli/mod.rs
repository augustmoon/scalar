//! CLI: `scalar <digits> [options]` and `scalar verify <digits>
//! --reference <file>`.
//!
//! Default output (unchanged from v1) is a single line
//! `3.<digits> time_ms=<elapsed>` on stdout; `--timings` adds a
//! phase breakdown on stderr and `--json` emits a machine-readable
//! object instead. `--digits-only` prints just the digits (for
//! piping into files), `--output FILE` writes them atomically,
//! `--round` rounds to nearest instead of truncating, `--sha256`
//! prints only the hash of the digit string, `--progress` reports
//! chunk completion on stderr, and `--checkpoint-path` +
//! `--resume` persist finished binary-splitting chunks so an
//! interrupted long run continues where it stopped (SIGINT/SIGTERM
//! then exit with code 3 and the resume hint). `--algorithm agm`
//! selects the independent Gauss–Legendre cross-check.
//! Default backend is the fastest compiled-in one in measurements
//! (malachite, then rug, then num-bigint); default thread count is
//! the physical core count where detectable (hyperthread siblings
//! share the AVX2 units the FFT kernels saturate), else available
//! parallelism. Every output goes through one locked-stdout write
//! helper, so `scalar 1000000 | head -c 100` exits quietly instead
//! of panicking on a broken pipe.
//!
//! Exit codes: 0 ok · 1 verify mismatch / IO error · 2 usage or
//! runtime error · 3 interrupted with checkpoint saved.

use crate::chudnovsky::{compute_pi_timed_ex, CheckpointOptions, Timings};
use std::io::Write;
use std::path::PathBuf;
use std::time::Instant;

/// Which series to compute with.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum Algorithm {
    #[default]
    Chudnovsky,
    /// Gauss–Legendre AGM (independent cross-check, slower).
    Agm,
}

impl Algorithm {
    pub fn parse(s: &str) -> Result<Self, String> {
        match s {
            "chudnovsky" => Ok(Self::Chudnovsky),
            "agm" => Ok(Self::Agm),
            other => Err(format!(
                "unknown algorithm {other:?} (expected chudnovsky or agm)"
            )),
        }
    }
}

/// Compute `digits` decimal digits with a named backend (or the
/// default), Chudnovsky, no checkpointing. Returns
/// `(digit_string_without_point, timings, backend_name)`.
pub fn compute(
    digits: usize,
    backend: Option<&str>,
    threads: usize,
) -> Result<(String, Timings, &'static str), String> {
    compute_full(digits, backend, threads, Algorithm::Chudnovsky, None, None)
}

/// Full dispatch used by the CLI: backend × algorithm, with
/// optional checkpointing/progress. Returns `(digits, timings,
/// backend_name)`.
pub fn compute_full(
    digits: usize,
    backend: Option<&str>,
    threads: usize,
    algorithm: Algorithm,
    checkpoint: Option<&CheckpointOptions>,
    on_progress: Option<&(dyn Fn(f64) + Sync)>,
) -> Result<(String, Timings, &'static str), String> {
    if checkpoint.is_some() && algorithm == Algorithm::Agm {
        return Err("--checkpoint-path is not supported with --algorithm agm".to_string());
    }
    let name = match backend {
        Some(n) => n.to_string(),
        None => default_backend()
            .ok_or_else(|| "no bigint backend compiled in".to_string())?
            .to_string(),
    };
    macro_rules! run {
        ($B:ty, $name:expr) => {{
            match algorithm {
                Algorithm::Chudnovsky => {
                    let (s, t) =
                        compute_pi_timed_ex::<$B>(digits, threads, checkpoint, on_progress)?;
                    Ok((s, t, $name))
                }
                Algorithm::Agm => {
                    let (s, t) = crate::chudnovsky::agm::compute_pi_agm::<$B>(digits, on_progress);
                    Ok((s, t, $name))
                }
            }
        }};
    }
    match name.as_str() {
        #[cfg(feature = "rug")]
        "rug" => run!(crate::backend::rug_backend::RugBackend, "rug"),
        #[cfg(feature = "malachite")]
        "malachite" => run!(
            crate::backend::malachite_backend::MalachiteBackend,
            "malachite"
        ),
        #[cfg(feature = "num-bigint")]
        "num-bigint" => run!(
            crate::backend::num_bigint_backend::NumBigIntBackend,
            "num-bigint"
        ),
        other => Err(format!(
            "backend {other:?} is not compiled into this binary (available: {})",
            crate::backend::available_backends().join(", ")
        )),
    }
}

pub fn default_backend() -> Option<&'static str> {
    crate::backend::available_backends().first().copied()
}

pub fn default_threads() -> usize {
    let logical = std::thread::available_parallelism()
        .map(|n| n.get())
        .unwrap_or(1);
    #[cfg(target_os = "linux")]
    if let Some(physical) = physical_cores_linux() {
        return physical.min(logical).max(1);
    }
    logical
}

/// Physical core count on Linux from sysfs topology: the number of
/// distinct `(package id, core id)` pairs across online CPUs.
/// Hyperthread siblings share a core id, so this counts cores, not
/// logical processors. `None` on any read/parse surprise — callers
/// fall back to the logical count.
#[cfg(target_os = "linux")]
fn physical_cores_linux() -> Option<usize> {
    use std::collections::HashSet;
    let mut cores: HashSet<(u32, u32)> = HashSet::new();
    for entry in std::fs::read_dir("/sys/devices/system/cpu").ok()? {
        let Ok(entry) = entry else { continue };
        let name = entry.file_name();
        let Some(name) = name.to_str() else { continue };
        let Some(idx) = name.strip_prefix("cpu") else {
            continue;
        };
        if idx.is_empty() || !idx.bytes().all(|b| b.is_ascii_digit()) {
            continue;
        }
        let topo = entry.path().join("topology");
        let read_id = |file: &str| -> Option<u32> {
            std::fs::read_to_string(topo.join(file))
                .ok()?
                .trim()
                .parse()
                .ok()
        };
        // `package_id` is empty on some kernels/configurations; there
        // is then effectively one package, which is the `unwrap_or`.
        if let Some(core) = read_id("core_id") {
            cores.insert((read_id("package_id").unwrap_or(0), core));
        }
    }
    if cores.is_empty() {
        None
    } else {
        Some(cores.len())
    }
}

/// Historical helper: formatted one-line result at `digits` decimals
/// using the default backend, single-threaded.
pub fn run(digits: usize) -> String {
    let start = Instant::now();
    let (s, _, _) = compute(digits, None, 1).expect("a backend must be compiled in");
    let elapsed = start.elapsed();
    if digits >= 1 {
        format!("3.{} time_ms={}\n", &s[1..], elapsed.as_millis())
    } else {
        format!("{s} time_ms={}\n", elapsed.as_millis())
    }
}

/// `3.<fraction>` rendering of a digit string without the point
/// (`"3"` alone when `digits == 0`).
pub fn format_pi(digit_string: &str, digits: usize) -> String {
    if digits == 0 {
        "3".to_string()
    } else {
        format!("3.{}", &digit_string[1..])
    }
}

/// Round a truncated digit string (computed to `digits + 1`
/// decimals, length `digits + 2`) to `digits` decimals: keep the
/// first `digits + 1` characters and increment when the first
/// dropped digit is >= '5'. For pi the kept prefix starts with
/// '3', so a carry chain like `2999` -> `3000` is the worst case.
pub fn round_digit_string(s: &str, digits: usize) -> String {
    assert!(
        s.len() >= digits + 2 || (digits == 0 && s.len() >= 2),
        "round_digit_string needs one extra digit beyond {digits} decimals"
    );
    let keep_len = digits + 1;
    let mut kept: Vec<u8> = s.as_bytes()[..keep_len].to_vec();
    if s.as_bytes()[keep_len] >= b'5' {
        let mut i = keep_len;
        loop {
            if i == 0 {
                // All nines: prepend a 1 (cannot happen for pi,
                // whose first kept digit is '3').
                kept.insert(0, b'1');
                break;
            }
            i -= 1;
            if kept[i] == b'9' {
                kept[i] = b'0';
            } else {
                kept[i] += 1;
                break;
            }
        }
    }
    String::from_utf8(kept).expect("digits are ASCII")
}

#[cfg(not(target_arch = "wasm32"))]
fn sha256_hex(digit_string: &str) -> Result<String, String> {
    use sha2::{Digest, Sha256};
    let digest = Sha256::digest(digit_string.as_bytes());
    Ok(digest.iter().map(|b| format!("{b:02x}")).collect())
}

#[cfg(target_arch = "wasm32")]
fn sha256_hex(_digit_string: &str) -> Result<String, String> {
    Err("sha256 is not available on this target".to_string())
}

/// Write `text` to stdout in one locked write. A broken pipe
/// (e.g. `| head`) is a clean exit 0; other IO errors exit 1.
fn print_stdout_or_exit(text: &str) {
    let stdout = std::io::stdout();
    let mut lock = stdout.lock();
    match lock.write_all(text.as_bytes()).and_then(|()| lock.flush()) {
        Ok(()) => {}
        Err(e) if e.kind() == std::io::ErrorKind::BrokenPipe => {
            std::process::exit(0);
        }
        Err(e) => {
            eprintln!("scalar: writing stdout: {e}");
            std::process::exit(1);
        }
    }
}

/// Atomic file write: write `<path>.tmp<pid>` in the same
/// directory, then rename over `path` (the v1 behaviour —
/// a killed run never leaves a truncated "result" behind).
fn write_file_atomic(path: &std::path::Path, content: &str) -> Result<(), String> {
    let mut tmp_os = path.as_os_str().to_owned();
    tmp_os.push(format!(".tmp{}", std::process::id()));
    let tmp = PathBuf::from(tmp_os);
    let write = (|| -> std::io::Result<()> {
        let mut f = std::fs::File::create(&tmp)?;
        f.write_all(content.as_bytes())?;
        f.sync_data()
    })();
    if let Err(e) = write {
        let _ = std::fs::remove_file(&tmp);
        return Err(format!("cannot write {}: {e}", path.display()));
    }
    std::fs::rename(&tmp, path)
        .map_err(|e| format!("cannot rename output to {}: {e}", path.display()))
}

fn default_checkpoint_path(output: Option<&std::path::Path>) -> PathBuf {
    match output {
        Some(p) => {
            let mut os = p.as_os_str().to_owned();
            os.push(".ckpt");
            PathBuf::from(os)
        }
        None => PathBuf::from("./scalar-checkpoint.ckpt"),
    }
}

/// Resolve a `--flag=value` token or a `--flag value` pair.
/// `args[*i]` is the flag token on entry; on the separate-value
/// form `*i` is advanced past the value. Errors when the value is
/// missing or looks like another flag. Shared with `bench`.
pub fn take_flag_value(
    args: &[String],
    i: &mut usize,
    token: &str,
    flag: &str,
) -> Result<String, String> {
    if let Some(eq) = token.find('=') {
        let value = &token[eq + 1..];
        if value.is_empty() {
            return Err(format!("{flag} needs a value"));
        }
        return Ok(value.to_string());
    }
    match args.get(*i + 1) {
        Some(value) if !value.starts_with('-') => {
            *i += 1;
            Ok(value.clone())
        }
        _ => Err(format!("{flag} needs a value")),
    }
}

fn usage(program: &str) -> String {
    format!(
        "usage: {program} <digits> [options]\n\
         usage: {program} verify <digits> --reference <file> [options]\n\
         available backends: {}\n\
         <digits> is the number of digits after the decimal point\n\
         \n\
         options:\n\
         \x20 --backend NAME        rug | malachite | num-bigint (default: fastest compiled in)\n\
         \x20 --threads N           worker threads (default: physical cores)\n\
         \x20 --algorithm NAME      chudnovsky (default) | agm (independent cross-check)\n\
         \x20 --timings             phase breakdown on stderr\n\
         \x20 --json                machine-readable result object\n\
         \x20 --digits-only         print only the digits (no time suffix)\n\
         \x20 --output FILE         write digits to FILE atomically\n\
         \x20 --round               round to nearest instead of truncating\n\
         \x20 --sha256              print only the SHA-256 of the digit string\n\
         \x20 --progress            report chunk completion on stderr\n\
         \x20 --checkpoint-path F   checkpoint file for interrupted long runs\n\
         \x20 --resume              resume from the checkpoint file\n\
         \x20 --chunks N            binary-splitting chunks for checkpointing (default 64)\n\
         \x20 --reference FILE      (verify) reference digit file to compare against\n\
         \x20 --help                this text\n\
         \n\
         exit codes: 0 ok · 1 verify mismatch / IO error · 2 usage/runtime · 3 interrupted (checkpoint saved)",
        crate::backend::available_backends().join(", ")
    )
}

#[derive(Debug, Clone, PartialEq, Eq)]
enum Mode {
    Compute,
    Verify,
}

/// Parsed command line (program name excluded by the caller logic
/// in [`parse_args`], which takes the full `env::args` vector).
#[derive(Debug)]
pub struct ParsedArgs {
    mode: Mode,
    help: bool,
    digits: Option<usize>,
    backend: Option<String>,
    threads: Option<usize>,
    algorithm: Algorithm,
    timings: bool,
    json: bool,
    digits_only: bool,
    sha256: bool,
    output: Option<PathBuf>,
    round: bool,
    progress: bool,
    reference: Option<PathBuf>,
    checkpoint_path: Option<PathBuf>,
    resume: bool,
    chunks: usize,
}

impl ParsedArgs {
    fn blank() -> Self {
        Self {
            mode: Mode::Compute,
            help: false,
            digits: None,
            backend: None,
            threads: None,
            algorithm: Algorithm::Chudnovsky,
            timings: false,
            json: false,
            digits_only: false,
            sha256: false,
            output: None,
            round: false,
            progress: false,
            reference: None,
            checkpoint_path: None,
            resume: false,
            chunks: 0,
        }
    }
}

/// Parse a full argv (including program name at index 0).
/// Pure and unit-tested; [`main_from_args`] is the thin shell.
pub fn parse_args(args: &[String]) -> Result<ParsedArgs, String> {
    let mut out = ParsedArgs::blank();
    let mut i = 1usize;
    if args.get(1).map(|s| s.as_str()) == Some("verify") {
        out.mode = Mode::Verify;
        i = 2;
    }
    while i < args.len() {
        let token = args[i].clone();
        let (flag, inline_value) = match token.find('=') {
            Some(eq) if token.starts_with("--") => {
                (&token[..eq], Some(token[eq + 1..].to_string()))
            }
            _ => (token.as_str(), None),
        };
        // Helper: current token's value for `--flag[=value]`.
        let value = |i: &mut usize, out_err: &str| -> Result<String, String> {
            if let Some(v) = &inline_value {
                if v.is_empty() {
                    return Err(out_err.to_string());
                }
                Ok(v.clone())
            } else {
                take_flag_value(args, i, &token, flag)
            }
        };
        match flag {
            "--help" | "-h" => {
                out.help = true;
                return Ok(out);
            }
            "--timings" => out.timings = true,
            "--json" => out.json = true,
            "--digits-only" => out.digits_only = true,
            "--sha256" => out.sha256 = true,
            "--round" => out.round = true,
            "--progress" => out.progress = true,
            "--resume" => out.resume = true,
            "--backend" => out.backend = Some(value(&mut i, "--backend needs a value")?),
            "--output" => {
                out.output = Some(PathBuf::from(value(&mut i, "--output needs a value")?))
            }
            "--reference" => {
                out.reference = Some(PathBuf::from(value(&mut i, "--reference needs a value")?))
            }
            "--checkpoint-path" => {
                out.checkpoint_path = Some(PathBuf::from(value(
                    &mut i,
                    "--checkpoint-path needs a value",
                )?))
            }
            "--threads" => {
                let v = value(&mut i, "--threads needs a value")?;
                out.threads = Some(
                    v.parse::<usize>()
                        .ok()
                        .filter(|n| *n >= 1)
                        .ok_or_else(|| "--threads needs a positive integer".to_string())?,
                );
            }
            "--chunks" => {
                let v = value(&mut i, "--chunks needs a value")?;
                out.chunks = v
                    .parse::<usize>()
                    .map_err(|_| "--chunks needs a non-negative integer".to_string())?;
            }
            "--algorithm" => {
                let v = value(&mut i, "--algorithm needs a value")?;
                out.algorithm = Algorithm::parse(&v)?;
            }
            other if !other.starts_with('-') => {
                if out.digits.is_some() {
                    return Err(format!("unexpected argument: {other}"));
                }
                out.digits = Some(
                    other
                        .parse::<usize>()
                        .map_err(|_| format!("invalid digits: {other}"))?,
                );
            }
            other => return Err(format!("unknown argument: {other}")),
        }
        i += 1;
    }
    if out.digits.is_none() {
        return Err("missing <digits>".to_string());
    }
    // Mode/conflict validation.
    if out.mode == Mode::Verify {
        if out.json || out.sha256 || out.digits_only || out.output.is_some() || out.round {
            return Err(
                "verify does not combine with --json/--sha256/--digits-only/--output/--round"
                    .to_string(),
            );
        }
        if out.checkpoint_path.is_some() || out.resume {
            return Err("verify does not combine with checkpointing".to_string());
        }
    } else if out.reference.is_some() {
        return Err("--reference is only valid with the verify subcommand".to_string());
    }
    if out.json && out.output.is_some() {
        return Err("--json does not combine with --output".to_string());
    }
    if out.json && out.sha256 {
        return Err("--json does not combine with --sha256".to_string());
    }
    if out.sha256 && out.output.is_some() {
        return Err("--sha256 does not combine with --output".to_string());
    }
    if out.algorithm == Algorithm::Agm && (out.checkpoint_path.is_some() || out.resume) {
        return Err("--checkpoint-path is not supported with --algorithm agm".to_string());
    }
    Ok(out)
}

pub fn main_from_args() {
    let args: Vec<String> = std::env::args().collect();
    let program = args
        .first()
        .cloned()
        .unwrap_or_else(|| "scalar".to_string());
    let parsed = match parse_args(&args) {
        Ok(p) => p,
        Err(e) => {
            eprintln!("{e}\n{}", usage(&program));
            std::process::exit(2);
        }
    };
    if parsed.help {
        print_stdout_or_exit(&format!("{}\n", usage(&program)));
        return;
    }
    let digits = parsed.digits.expect("parser requires digits");
    let requested_threads = parsed.threads.unwrap_or_else(default_threads);
    let threads = crate::chudnovsky::clamp_threads(requested_threads);
    let reported_threads = if parsed.algorithm == Algorithm::Agm {
        1
    } else {
        threads
    };

    let checkpoint = if parsed.checkpoint_path.is_some() || parsed.resume {
        crate::chudnovsky::install_interruption_handlers();
        Some(CheckpointOptions {
            path: parsed
                .checkpoint_path
                .clone()
                .unwrap_or_else(|| default_checkpoint_path(parsed.output.as_deref())),
            chunks: parsed.chunks,
            resume: parsed.resume,
        })
    } else {
        None
    };
    let progress_cb = |frac: f64| {
        eprint!("\rcomputing… {:>3.0}%", (frac * 100.0).round());
        let _ = std::io::stderr().flush();
    };
    let on_progress: Option<&(dyn Fn(f64) + Sync)> = if parsed.progress || checkpoint.is_some() {
        // Checkpointed runs also get progress on stderr: it is the
        // only signal during a multi-minute computation.
        Some(&progress_cb)
    } else {
        None
    };

    let compute_digits = if parsed.round { digits + 1 } else { digits };
    let start = Instant::now();
    let result = compute_full(
        compute_digits,
        parsed.backend.as_deref(),
        threads,
        parsed.algorithm,
        checkpoint.as_ref(),
        on_progress,
    );
    let (s, timings, backend_name) = match result {
        Ok(v) => v,
        Err(e) if e == "interrupted" => {
            if let Some(opts) = &checkpoint {
                eprintln!(
                    "\ninterrupted — progress checkpointed to {}; resume with --resume",
                    opts.path.display()
                );
            } else {
                eprintln!("\ninterrupted");
            }
            std::process::exit(3);
        }
        Err(e) => {
            eprintln!("{e}");
            std::process::exit(2);
        }
    };
    let elapsed = start.elapsed();
    if parsed.progress || checkpoint.is_some() {
        eprintln!();
    }
    let s = if parsed.round {
        round_digit_string(&s, digits)
    } else {
        s
    };

    if parsed.mode == Mode::Verify {
        run_verify(&parsed, digits, &s, backend_name);
    }
    if parsed.json {
        print_stdout_or_exit(&format!(
            "{{\"digits\":{},\"backend\":\"{}\",\"threads\":{},\"time_ms\":{},\
             \"binary_splitting_ms\":{},\"sqrt_and_divide_ms\":{},\"decimal_conversion_ms\":{}}}\n",
            digits,
            backend_name,
            reported_threads,
            elapsed.as_millis(),
            timings.binary_splitting.as_millis(),
            timings.sqrt_and_divide.as_millis(),
            timings.decimal_conversion.as_millis(),
        ));
        return;
    }
    if parsed.timings {
        eprintln!(
            "backend={} threads={} bs_ms={} sqrt_div_ms={} decimal_ms={} total_ms={}",
            backend_name,
            reported_threads,
            timings.binary_splitting.as_millis(),
            timings.sqrt_and_divide.as_millis(),
            timings.decimal_conversion.as_millis(),
            elapsed.as_millis(),
        );
    }
    if parsed.sha256 {
        match sha256_hex(&s) {
            Ok(hex) => print_stdout_or_exit(&format!("{hex}\n")),
            Err(e) => {
                eprintln!("{e}");
                std::process::exit(1);
            }
        }
        return;
    }
    let formatted = format_pi(&s, digits);
    if let Some(path) = &parsed.output {
        if let Err(e) = write_file_atomic(path, &format!("{formatted}\n")) {
            eprintln!("scalar: {e}");
            std::process::exit(1);
        }
        return;
    }
    if parsed.digits_only {
        print_stdout_or_exit(&format!("{formatted}\n"));
        return;
    }
    print_stdout_or_exit(&format!("{formatted} time_ms={}\n", elapsed.as_millis()));
}

/// Verify the computed digit string against a reference file
/// (fixture format: digit string with optional decimal point and
/// whitespace). Exits 0 on match, 1 on mismatch/short reference,
/// 2 on IO errors.
fn run_verify(parsed: &ParsedArgs, digits: usize, s: &str, backend_name: &str) -> ! {
    let path = parsed
        .reference
        .clone()
        .unwrap_or_else(|| PathBuf::from(format!("fixtures/pi_{digits}.txt")));
    let text = match std::fs::read_to_string(&path) {
        Ok(t) => t,
        Err(e) => {
            eprintln!("scalar: cannot read reference {}: {e}", path.display());
            std::process::exit(2);
        }
    };
    let reference: String = text.chars().filter(|c| c.is_ascii_digit()).collect();
    if reference.len() < digits + 1 {
        eprintln!(
            "MISMATCH: reference {} has {} digits, need {}",
            path.display(),
            reference.len(),
            digits + 1
        );
        std::process::exit(1);
    }
    let expected = &reference[..digits + 1];
    if expected == s {
        print_stdout_or_exit(&format!(
            "OK: {} digits verified against {} (backend {})\n",
            digits,
            path.display(),
            backend_name
        ));
        std::process::exit(0);
    }
    let at = expected
        .bytes()
        .zip(s.bytes())
        .position(|(a, b)| a != b)
        .unwrap_or(0);
    eprintln!(
        "MISMATCH: first difference at digit index {at} (expected {}, computed {})",
        expected.as_bytes()[at] as char,
        s.as_bytes()[at] as char
    );
    std::process::exit(1);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn default_threads_is_sane() {
        let logical = std::thread::available_parallelism()
            .map(|n| n.get())
            .unwrap_or(1);
        let d = default_threads();
        assert!(
            d >= 1 && d <= logical,
            "default_threads={d} logical={logical}"
        );
    }

    #[test]
    fn run_formats_point_after_first_digit() {
        assert!(run(10).starts_with("3.1415926535 time_ms="), "{}", run(10));
        assert!(run(0).starts_with("3 time_ms="));
    }

    #[test]
    fn compute_dispatches_and_rejects_unknown_backends() {
        let (s, timings, name) = compute(100, None, 1).unwrap();
        assert!(["rug", "malachite", "num-bigint"].contains(&name));
        assert_eq!(s.len(), 101);
        assert!(s.starts_with("31415926535"));
        let _ = timings;
        assert!(compute(100, Some("nope"), 1).is_err());
    }

    fn argv(parts: &[&str]) -> Vec<String> {
        parts.iter().map(|s| s.to_string()).collect()
    }

    #[test]
    fn parse_basic_and_equals_forms() {
        let p = parse_args(&argv(&[
            "scalar",
            "1000",
            "--backend=rug",
            "--threads=4",
            "--json",
        ]))
        .unwrap();
        assert_eq!(p.digits, Some(1000));
        assert_eq!(p.backend.as_deref(), Some("rug"));
        assert_eq!(p.threads, Some(4));
        assert!(p.json);
        let p = parse_args(&argv(&["scalar", "100", "--backend", "malachite"])).unwrap();
        assert_eq!(p.backend.as_deref(), Some("malachite"));
    }

    #[test]
    fn parse_rejects_bad_input_without_panicking() {
        for bad in [
            argv(&["scalar"]),
            argv(&["scalar", "100", "--threads"]),
            argv(&["scalar", "100", "--threads", "0"]),
            argv(&["scalar", "100", "--threads", "x"]),
            argv(&["scalar", "100", "--nope"]),
            argv(&["scalar", "100", "200"]),
            argv(&["scalar", "abc"]),
            argv(&["scalar", "100", "--json", "--output", "f"]),
            argv(&["scalar", "100", "--backend"]),
            argv(&["scalar", "--backend"]),
        ] {
            assert!(parse_args(&bad).is_err(), "{bad:?}");
        }
    }

    #[test]
    fn parse_verify_and_output_modes() {
        let p = parse_args(&argv(&[
            "scalar",
            "verify",
            "10000",
            "--reference",
            "fixtures/pi_10000.txt",
        ]))
        .unwrap();
        assert_eq!(p.mode, Mode::Verify);
        assert_eq!(p.digits, Some(10000));
        assert!(parse_args(&argv(&["scalar", "verify", "100", "--json"])).is_err());
        let p = parse_args(&argv(&["scalar", "100", "--output=pi.txt", "--round"])).unwrap();
        assert_eq!(p.output, Some(PathBuf::from("pi.txt")));
        assert!(p.round);
    }

    #[test]
    fn round_digit_string_cases() {
        // 11 decimals computed, round to 10: next digit 8 -> up.
        let s = "314159265358"; // pi to 11 decimals is ...58979; use synthetic
        assert_eq!(round_digit_string(s, 10), "31415926536");
        assert_eq!(round_digit_string("314159265354", 10), "31415926535");
        assert_eq!(round_digit_string("29995", 3), "3000");
        assert_eq!(round_digit_string("31415", 0), "3");
        assert_eq!(round_digit_string("35", 0), "4");
        assert_eq!(format_pi("314159", 5), "3.14159");
        assert_eq!(format_pi("3", 0), "3");
    }

    #[test]
    fn take_flag_value_forms() {
        let args = argv(&["scalar", "--threads=8", "--threads", "4"]);
        let mut i = 0;
        assert_eq!(
            take_flag_value(&args, &mut i, &args[1], "--threads").unwrap(),
            "8"
        );
        assert_eq!(i, 0);
        i = 2;
        assert_eq!(
            take_flag_value(&args, &mut i, &args[2], "--threads").unwrap(),
            "4"
        );
        assert_eq!(i, 3);
        assert!(take_flag_value(&args, &mut i, "--threads", "--threads").is_err());
    }
}
