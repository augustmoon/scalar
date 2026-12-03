#!/usr/bin/env python3
"""Compare a generated decimal expansion of pi with a reference file.

The reference and generated inputs may use either a decimal point
("3.14159...") or a digits-only form ("314159...").  Whitespace and line
breaks are ignored.  Leading zeroes in the integer part are canonicalized.
No other characters are silently ignored.

The comparison is exact: a prefix match with a different length is reported
as a mismatch, and extra generated digits are never discarded.
"""

from __future__ import annotations

import argparse
import sys
from dataclasses import dataclass
from pathlib import Path


class FormatError(ValueError):
    pass


@dataclass(frozen=True)
class Expansion:
    sign: int
    integer: str
    fraction: str
    had_point: bool

    @property
    def digits(self) -> str:
        return self.integer + self.fraction

    @property
    def fractional_offset(self) -> int:
        return len(self.integer)


def parse_expansion(text: str, label: str) -> Expansion:
    compact = "".join(
        character for character in text
        if not character.isspace()
    )

    if not compact:
        raise FormatError(f"{label}: no digits found")

    sign = 1
    if compact[0] in "+-":
        sign = -1 if compact[0] == "-" else 1
        compact = compact[1:]

    if not compact:
        raise FormatError(f"{label}: sign without digits")

    if compact.count(".") > 1:
        raise FormatError(f"{label}: more than one decimal point")

    had_point = "." in compact

    if had_point:
        integer, fraction = compact.split(".", 1)
    else:
        integer, fraction = compact, ""

    if integer == "" and fraction == "":
        raise FormatError(f"{label}: no digits found")

    for character in integer + fraction:
        if character < "0" or character > "9":
            raise FormatError(
                f"{label}: invalid character {character!r}; "
                "only digits, one decimal point, whitespace, and an "
                "optional sign are accepted"
            )

    if integer == "":
        integer = "0"

    if integer != "0":
        integer = integer.lstrip("0")
    else:
        integer = "0"

    return Expansion(sign, integer, fraction, had_point)


def compare(reference: Expansion, generated: Expansion) -> tuple[bool, str]:
    if reference.sign != generated.sign:
        return (
            False,
            "sign mismatch: reference is "
            f"{'+' if reference.sign > 0 else '-'}, generated is "
            f"{'+' if generated.sign > 0 else '-'}",
        )

    ref_digits = reference.digits
    gen_digits = generated.digits

    matching = 0
    limit = min(len(ref_digits), len(gen_digits))

    while matching < limit and ref_digits[matching] == gen_digits[matching]:
        matching += 1

    common = (
        f"reference: {len(reference.integer)} integer digit(s), "
        f"{len(reference.fraction)} fractional digit(s)"
        + (" with decimal point" if reference.had_point else " without")
        + f"; generated: {len(generated.integer)} integer digit(s), "
        f"{len(generated.fraction)} fractional digit(s)"
        + (" with decimal point" if generated.had_point else " without")
    )

    if matching == len(ref_digits) == len(gen_digits):
        return True, (
            f"PASS: {matching} digits match exactly "
            f"({len(reference.fraction)} fractional digits); {common}"
        )

    fractional_index = max(0, matching - reference.fractional_offset)

    if matching == len(ref_digits) and len(gen_digits) > len(ref_digits):
        return False, (
            "FAIL: generated expansion is longer than the reference; "
            f"first {matching} digits match, but the generated output has "
            f"{len(gen_digits) - matching} extra digit(s). "
            f"First extra digit: {gen_digits[matching]!r}. {common}"
        )

    if matching == len(gen_digits) and len(ref_digits) > len(gen_digits):
        return False, (
            "FAIL: generated expansion is shorter than the reference; "
            f"first {matching} digits match, then the generated output "
            f"ends while {len(ref_digits) - matching} reference digit(s) "
            f"remain. Next expected digit: {ref_digits[matching]!r}. "
            f"{common}"
        )

    expected = ref_digits[matching] if matching < len(ref_digits) else "<end>"
    actual = gen_digits[matching] if matching < len(gen_digits) else "<end>"

    return False, (
        "FAIL: digit mismatch at overall index "
        f"{matching} (fractional index {fractional_index}). "
        f"Expected {expected!r}, generated {actual!r}. "
        f"{matching} leading digit(s) match. {common}"
    )


def inspect_file(path: Path) -> int:
    try:
        text = path.read_text(encoding="utf-8")
    except OSError as error:
        print(f"cannot read {path}: {error}", file=sys.stderr)
        return 2

    try:
        expansion = parse_expansion(text, str(path))
    except FormatError as error:
        print(f"invalid reference: {error}", file=sys.stderr)
        return 2

    print(f"file: {path}")
    print(f"bytes: {path.stat().st_size}")
    print(f"decimal point: {'yes' if expansion.had_point else 'no'}")
    print(f"integer digits: {len(expansion.integer)}")
    print(f"fractional digits: {len(expansion.fraction)}")
    print(f"total digits: {len(expansion.digits)}")
    print(f"first digit(s): {expansion.digits[:32]}")
    print(f"final digit(s): {expansion.digits[-32:]}")
    print(f"empty / whitespace-only lines present: "
          f"{any(line.strip() == '' for line in text.splitlines())}")
    return 0


def self_test() -> int:
    checks: list[tuple[str, str, bool]] = [
        ("3.14159", "314159", True),
        ("3.14159", "3.14159", True),
        ("3.14159", " 3.14\n159\t", True),
        ("-3.14159", "-314159", True),
        ("3.14159", "3.14158", False),
        ("3.14159", "3.1415", False),
        ("3.14159", "3.141590", False),
        ("3.14159", "3.14159\n999", False),
        ("003.14159", "3.14159", True),
        ("3.14159", "4.14159", False),
        ("3.14159", "-3.14159", False),
    ]

    for reference_text, generated_text, expected_pass in checks:
        reference = parse_expansion(reference_text, "reference")
        generated = parse_expansion(generated_text, "generated")
        passed, message = compare(reference, generated)

        if passed != expected_pass:
            print(
                "SELF-TEST FAIL: "
                f"{reference_text!r} vs {generated_text!r}: {message}",
                file=sys.stderr,
            )
            return 1

    invalid = ["", "   ", ".", "+", "3.1.4", "3,14", "pi=3.14"]
    for text in invalid:
        try:
            parse_expansion(text, "invalid")
        except FormatError:
            continue
        print(f"SELF-TEST FAIL: accepted invalid input {text!r}",
              file=sys.stderr)
        return 1

    print(f"PASS: {len(checks)} comparison self-tests and "
          f"{len(invalid)} rejection self-tests")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--reference", type=Path,
                        help="reference expansion file")
    parser.add_argument("--generated", type=Path,
                        help="generated expansion file; use '-' for stdin")
    parser.add_argument("--inspect", type=Path,
                        help="print formatting statistics and exit")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()

    if args.self_test:
        return self_test()

    if args.inspect is not None:
        return inspect_file(args.inspect)

    if args.reference is None or args.generated is None:
        parser.error("--reference and --generated are required "
                     "unless --self-test or --inspect is used")

    try:
        reference_text = args.reference.read_text(encoding="utf-8")
    except OSError as error:
        print(f"cannot read reference {args.reference}: {error}",
              file=sys.stderr)
        return 2

    if str(args.generated) == "-":
        generated_text = sys.stdin.read()
        generated_label = "<stdin>"
    else:
        try:
            generated_text = args.generated.read_text(encoding="utf-8")
        except OSError as error:
            print(f"cannot read generated {args.generated}: {error}",
                  file=sys.stderr)
            return 2
        generated_label = str(args.generated)

    try:
        reference = parse_expansion(reference_text, str(args.reference))
        generated = parse_expansion(generated_text, generated_label)
    except FormatError as error:
        print(f"invalid expansion: {error}", file=sys.stderr)
        return 2

    ok, message = compare(reference, generated)
    print(message)
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
