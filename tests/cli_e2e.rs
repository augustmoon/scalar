//! End-to-end tests for the built `scalar` / `bench` binaries:
//! output modes, `--round`, `--sha256`, `verify`, broken-pipe
//! behaviour, thread clamping, and the bench parser regressions
//! (missing flag values / `--repeat 0` used to panic).

use std::io::Read;
use std::process::{Command, Stdio};

fn scalar() -> Command {
    Command::new(env!("CARGO_BIN_EXE_scalar"))
}

fn bench_bin() -> Command {
    Command::new(env!("CARGO_BIN_EXE_bench"))
}

fn fixture(digits: usize) -> String {
    std::fs::read_to_string(format!(
        "{}/fixtures/pi_{digits}.txt",
        env!("CARGO_MANIFEST_DIR")
    ))
    .unwrap()
    .trim()
    .to_string()
}

fn formatted(digits: usize) -> String {
    let f = fixture(digits);
    format!("3.{}", &f[1..])
}

fn temp(name: &str) -> std::path::PathBuf {
    std::env::temp_dir().join(format!("scalar-e2e-{}-{name}", std::process::id()))
}

#[test]
fn digits_only_and_default_suffix() {
    let out = scalar().args(["1000", "--digits-only"]).output().unwrap();
    assert!(out.status.success(), "{:?}", out.status);
    assert_eq!(
        String::from_utf8(out.stdout).unwrap(),
        formatted(1000) + "\n"
    );

    let out = scalar().args(["100"]).output().unwrap();
    let text = String::from_utf8(out.stdout).unwrap();
    assert!(text.starts_with("3.1415926535"), "{text}");
    assert!(
        text.trim_end().ends_with("time_ms=0") || text.contains("time_ms="),
        "{text}"
    );
}

#[test]
fn round_output_and_sha256() {
    let out = scalar()
        .args(["10", "--round", "--digits-only"])
        .output()
        .unwrap();
    assert_eq!(String::from_utf8(out.stdout).unwrap(), "3.1415926536\n");

    let out = scalar().args(["1000", "--sha256"]).output().unwrap();
    let got = String::from_utf8(out.stdout).unwrap();
    let checksums = std::fs::read_to_string(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/fixtures/checksums.sha256"
    ))
    .unwrap();
    let expected = checksums
        .lines()
        .find(|l| l.starts_with("pi_1000.txt"))
        .unwrap()
        .split_whitespace()
        .nth(1)
        .unwrap();
    assert_eq!(got.trim(), expected);
}

#[test]
fn output_file_is_digits_only_and_atomic() {
    let path = temp("out.txt");
    let out = scalar()
        .args(["1000", "--output"])
        .arg(&path)
        .output()
        .unwrap();
    assert!(out.status.success());
    assert!(out.stdout.is_empty());
    let content = std::fs::read_to_string(&path).unwrap();
    assert_eq!(content, formatted(1000) + "\n");
    assert!(!content.contains("time_ms"));
    let _ = std::fs::remove_file(&path);
}

#[test]
fn verify_ok_and_mismatch() {
    let reference = format!("{}/fixtures/pi_1000.txt", env!("CARGO_MANIFEST_DIR"));
    let out = scalar()
        .args(["verify", "1000", "--reference"])
        .arg(&reference)
        .output()
        .unwrap();
    assert!(
        out.status.success(),
        "{:?}",
        String::from_utf8_lossy(&out.stderr)
    );
    assert!(String::from_utf8_lossy(&out.stdout).contains("OK"));

    let bad = temp("bad_reference.txt");
    std::fs::write(&bad, "31415999999999999999\n").unwrap();
    let out = scalar()
        .args(["verify", "20", "--reference"])
        .arg(&bad)
        .output()
        .unwrap();
    assert_eq!(out.status.code(), Some(1));
    assert!(String::from_utf8_lossy(&out.stderr).contains("MISMATCH"));
    let _ = std::fs::remove_file(&bad);
}

#[test]
fn agm_algorithm_matches_fixture() {
    let out = scalar()
        .args(["1000", "--algorithm", "agm", "--digits-only"])
        .output()
        .unwrap();
    assert!(
        out.status.success(),
        "{:?}",
        String::from_utf8_lossy(&out.stderr)
    );
    assert_eq!(
        String::from_utf8(out.stdout).unwrap(),
        formatted(1000) + "\n"
    );
}

#[test]
fn huge_threads_are_clamped() {
    let out = scalar()
        .args(["100000", "--threads", "9999", "--json"])
        .output()
        .unwrap();
    assert!(
        out.status.success(),
        "{:?}",
        String::from_utf8_lossy(&out.stderr)
    );
    let text = String::from_utf8(out.stdout).unwrap();
    assert!(!text.contains("\"threads\":9999"), "{text}");
}

#[test]
fn checkpoint_run_completes_and_cleans_up() {
    let path = temp("run.ckpt");
    let out = scalar()
        .args(["10000", "--checkpoint-path"])
        .arg(&path)
        .args(["--chunks", "8", "--digits-only"])
        .output()
        .unwrap();
    assert!(
        out.status.success(),
        "{:?}",
        String::from_utf8_lossy(&out.stderr)
    );
    assert_eq!(
        String::from_utf8(out.stdout).unwrap(),
        formatted(10000) + "\n"
    );
    assert!(!path.exists(), "checkpoint removed after success");
}

#[test]
fn broken_pipe_exits_zero_not_panic() {
    let mut child = scalar()
        .args(["200000", "--digits-only", "--threads", "1"])
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .unwrap();
    let mut buf = [0u8; 10];
    child.stdout.take().unwrap().read_exact(&mut buf).unwrap();
    // Dropping the reader closes the pipe; the writer then sees
    // EPIPE on its next write and must exit 0 (not panic = 101).
    let status = child.wait().unwrap();
    assert_eq!(status.code(), Some(0), "status={status:?}");
}

#[test]
fn bench_parser_regressions() {
    for args in [
        vec!["--digits"],
        vec!["--repeat", "0"],
        vec!["--threads", "0"],
        vec!["--digits", "abc"],
    ] {
        let out = bench_bin().args(&args).output().unwrap();
        assert_eq!(out.status.code(), Some(2), "{args:?}");
        let stderr = String::from_utf8_lossy(&out.stderr);
        assert!(!stderr.contains("panicked"), "{args:?}: {stderr}");
    }
    let out = bench_bin()
        .args(["--digits=1000", "--repeat=1", "--threads=1"])
        .output()
        .unwrap();
    assert!(
        out.status.success(),
        "{:?}",
        String::from_utf8_lossy(&out.stderr)
    );
}
