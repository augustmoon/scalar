
import subprocess
import sys

if hasattr(sys, "set_int_max_str_digits"):
    sys.set_int_max_str_digits(0)

executable = sys.argv[1] if len(sys.argv) > 1 else "./build/karatsuba-bench"

print("running C++ benchmark...\n")

process = subprocess.run(
    [executable],
    capture_output=True,
    text=True,
    check=True,
)

lines = process.stdout.splitlines()

if not lines or lines[0] != "KARATSUBA_BENCH_V1":
    raise RuntimeError("Unexpected benchmark output")

passed = 0

for line in lines[1:]:
    fields = line.split("\t")

    if len(fields) != 6 or fields[0] != "CASE":
        raise RuntimeError(f"Malformed benchmark line: {line[:100]}")

    limbs = int(fields[1])
    a = int(fields[2])
    b = int(fields[3])
    actual = int(fields[4])
    average_ns = float(fields[5])

    expected = a * b

    if actual != expected:
        print(f"FAIL: {limbs} limbs")
        print(f"Expected: {expected}")
        print(f"Actual:   {actual}")
        sys.exit(1)

    milliseconds = average_ns / 1_000_000
    digits = len(str(actual))

    print(
        f"PASS | {limbs:4} limbs | "
        f"{digits:6} result digits | "
        f"{milliseconds:10.3f} ms average"
    )

    passed += 1

print(f"\nAll {passed} multiplication cases passed.")
