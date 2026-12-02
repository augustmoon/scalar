
#include "bigint.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>

int main() {
    // Construction and decimal conversion.
    assert(BigInt(0).to_string() == "0");
    assert(BigInt(12345).to_string() == "12345");
    assert(BigInt(-12345).to_string() == "-12345");

    // Signed addition and subtraction.
    assert((BigInt(10) + BigInt(20)).to_string() == "30");
    assert((BigInt(-10) + BigInt(20)).to_string() == "10");
    assert((BigInt(-10) + BigInt(-20)).to_string() == "-30");
    assert((BigInt(10) - BigInt(20)).to_string() == "-10");
    assert((BigInt(-10) - BigInt(-20)).to_string() == "10");

    // Minimum signed 64-bit value.
    assert(
        BigInt(std::numeric_limits<std::int64_t>::min()).to_string()
        == "-9223372036854775808"
    );

    // Basic multiplication and signs.
    assert((BigInt(7) * BigInt(5)).to_string() == "35");
    assert((BigInt(-7) * BigInt(5)).to_string() == "-35");
    assert((BigInt(-7) * BigInt(-5)).to_string() == "35");
    assert((BigInt(0) * BigInt(999)).to_string() == "0");

    // Multiplication beyond uint64_t.
    assert(
        (BigInt(4294967295LL) * BigInt(4294967295LL)).to_string()
        == "18446744065119617025"
    );

    // Compound multiplication.
    BigInt compound = 12;
    compound *= 13;
    assert(compound.to_string() == "156");

    // Build a 1024-digit number to exercise recursive Karatsuba.
    BigInt large = 1;

    for (int i = 0; i < 128; ++i)
        large *= BigInt(10);

    // (x + 1)(x - 1) == x² - 1.
    assert(
        (large + BigInt(1)) * (large - BigInt(1))
        == large * large - BigInt(1)
    );

    // Negative large multiplication.
    assert(
        (BigInt(-1) * large).to_string()
        == "-" + large.to_string()
    );

    std::cout << "All BigInt tests passed.\n";
    return 0;
}
