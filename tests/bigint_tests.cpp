#include "bigint.hpp"

#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

int checks = 0;

[[noreturn]] void fail(const std::string& message) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
}

void expect(bool condition, const std::string& message) {
    if (!condition)
        fail(message);
    ++checks;
}

void expect_equal(
    const BigInt& actual,
    const BigInt& expected,
    const std::string& message
) {
    if (actual != expected) {
        std::cerr << message << '\n'
                  << "  actual:   " << actual.to_string() << '\n'
                  << "  expected: " << expected.to_string() << '\n';
        std::exit(1);
    }
    ++checks;
}

void expect_string(
    const BigInt& value,
    std::string_view expected,
    const std::string& message
) {
    if (value.to_string() != expected) {
        std::cerr << message << '\n'
                  << "  actual:   " << value.to_string() << '\n'
                  << "  expected: " << expected << '\n';
        std::exit(1);
    }
    ++checks;
}

template <typename Exception, typename Function>
void expect_throws(Function&& function, const std::string& message) {
    try {
        function();
    } catch (const Exception&) {
        ++checks;
        return;
    } catch (const std::exception& error) {
        fail(message + " (wrong exception: " + error.what() + ")");
    } catch (...) {
        fail(message + " (non-standard exception)");
    }

    fail(message + " (no exception thrown)");
}

void expect_zero_is_canonical(const BigInt& value, const std::string& context) {
    if (value.is_zero()) {
        expect(!value.is_negative(), context + ": zero must not be negative");
        expect(value.limb_count() == 0, context + ": zero has limbs");
        expect_string(value, "0", context + ": zero formatting");
    }
}

} // namespace

int main() {
    // ------------------------------------------------------------------
    // Constructors and representation
    // ------------------------------------------------------------------
    expect_string(BigInt(), "0", "default construction");
    expect_string(BigInt(0), "0", "int zero");
    expect_string(BigInt(-0), "0", "negative zero literal");
    expect_string(BigInt(std::int8_t{-5}), "-5", "int8");
    expect_string(BigInt(std::uint8_t{250}), "250", "uint8");
    expect_string(BigInt(std::int16_t{-1234}), "-1234", "int16");
    expect_string(BigInt(std::uint16_t{65535}), "65535", "uint16");
    expect_string(BigInt(std::int32_t{-123456}), "-123456", "int32");
    expect_string(BigInt(std::uint32_t{4294967295U}), "4294967295", "uint32");
    expect_string(
        BigInt(std::numeric_limits<std::int64_t>::min()),
        "-9223372036854775808",
        "int64 min"
    );
    expect_string(
        BigInt(std::numeric_limits<std::int64_t>::max()),
        "9223372036854775807",
        "int64 max"
    );
    expect_string(
        BigInt(std::numeric_limits<std::uint64_t>::max()),
        "18446744073709551615",
        "uint64 max"
    );

    expect_zero_is_canonical(BigInt(0), "zero constructor");
    expect(BigInt(0) == BigInt("-0"), "zero equality across parse");
    expect(BigInt(0) == BigInt("+000"), "zero equality with plus/zeros");

    // ------------------------------------------------------------------
    // Decimal parsing and formatting
    // ------------------------------------------------------------------
    expect_string(BigInt("0"), "0", "parse zero");
    expect_string(BigInt("-0"), "0", "parse negative zero");
    expect_string(BigInt("+0"), "0", "parse plus zero");
    expect_string(BigInt("0000123"), "123", "parse leading zeros");
    expect_string(BigInt("-0000123"), "-123", "parse negative leading zeros");
    expect_string(BigInt("+42"), "42", "parse plus sign");
    expect(BigInt("123456789012345678901234567890").to_string()
               == "123456789012345678901234567890",
           "parse 30 digits");
    expect(BigInt(std::string(2000, '9')).to_string()
               == std::string(2000, '9'),
           "parse 2000 digits");

    const std::vector<std::string> invalid_decimal = {
        "", "+", "-", " 1", "1 ", "1 2", "1.0", "0x10", "1a",
        "--1", "+-1", "12-", "１２３"
    };
    for (const std::string& text : invalid_decimal) {
        expect_throws<std::invalid_argument>(
            [&text] { BigInt value(text); (void)value; },
            "invalid decimal accepted: " + text
        );
    }

    // ------------------------------------------------------------------
    // Addition and subtraction
    // ------------------------------------------------------------------
    expect_string(BigInt(10) + BigInt(20), "30", "positive addition");
    expect_string(BigInt(-10) + BigInt(20), "10", "mixed addition");
    expect_string(BigInt(-10) + BigInt(-20), "-30", "negative addition");
    expect_string(BigInt(10) - BigInt(20), "-10", "positive subtraction");
    expect_string(BigInt(-10) - BigInt(-20), "10", "negative subtraction");
    expect_string(BigInt(-10) - BigInt(20), "-30", "mixed subtraction");

    const BigInt max_u64 = BigInt(std::numeric_limits<std::uint64_t>::max());
    expect_string(max_u64 + max_u64, "36893488147419103230",
                  "carry across two limbs");
    expect_string(max_u64 - BigInt(1), "18446744073709551614",
                  "borrow across limbs");
    expect_equal(max_u64 + BigInt(1) - BigInt(1), max_u64,
                 "add/subtract inverse");
    expect_equal(BigInt(12345) - BigInt(12345), BigInt(0),
                 "equal magnitudes cancel");
    expect_zero_is_canonical(BigInt(5) - BigInt(5), "cancellation");

    expect(BigInt(-5) < BigInt(-4), "negative ordering");
    expect(BigInt(-5) < BigInt(0), "negative less than zero");
    expect(BigInt(0) < BigInt(5), "zero less than positive");
    expect(compare(BigInt(7), BigInt(7)) == 0, "compare equal");
    expect(compare(BigInt(-7), BigInt(7)) < 0, "compare signs");
    expect(compare(BigInt(-8), BigInt(-7)) < 0, "compare negative magnitudes");

    // ------------------------------------------------------------------
    // Multiplication
    // ------------------------------------------------------------------
    expect_string(BigInt(7) * BigInt(5), "35", "multiplication");
    expect_string(BigInt(-7) * BigInt(5), "-35", "negative multiplication");
    expect_string(BigInt(-7) * BigInt(-5), "35", "double negative multiply");
    expect_string(BigInt(0) * BigInt(999), "0", "zero multiplication");
    expect_string(
        BigInt(4294967295LL) * BigInt(4294967295LL),
        "18446744065119617025",
        "max 32-bit limb square"
    );
    expect_equal(
        (BigInt("123456789012345678901234567890")
            * BigInt("987654321098765432109876543210")),
        BigInt("121932631137021795226185032733622923332237463801111263526900"),
        "large known product"
    );

    const BigInt large = BigInt(10).pow(128);
    expect_equal(
        (large + BigInt(1)) * (large - BigInt(1)),
        large * large - BigInt(1),
        "(x+1)(x-1) identity"
    );
    expect_string(BigInt(-1) * large, "-" + large.to_string(),
                  "negative large product");

    // ------------------------------------------------------------------
    // Division and modulo
    // ------------------------------------------------------------------
    {
        const auto [q, r] = BigInt::divmod(BigInt(100), BigInt(7));
        expect_string(q, "14", "divmod quotient");
        expect_string(r, "2", "divmod remainder");
    }
    {
        const auto [q, r] = BigInt::divmod(BigInt(-100), BigInt(7));
        expect_string(q, "-14", "negative dividend quotient");
        expect_string(r, "-2", "negative dividend remainder");
    }
    {
        const auto [q, r] = BigInt::divmod(BigInt(100), BigInt(-7));
        expect_string(q, "-14", "negative divisor quotient");
        expect_string(r, "2", "negative divisor remainder");
    }
    {
        const auto [q, r] = BigInt::divmod(BigInt(-100), BigInt(-7));
        expect_string(q, "14", "double negative quotient");
        expect_string(r, "-2", "double negative remainder");
    }

    expect_string(BigInt(3) / BigInt(5), "0", "smaller dividend quotient");
    expect_string(BigInt(3) % BigInt(5), "3", "smaller dividend remainder");
    expect_string(BigInt(5) / BigInt(5), "1", "equal division");
    expect_string(BigInt(-5) / BigInt(5), "-1", "equal negative division");
    expect_string(BigInt(0) / BigInt(5), "0", "zero dividend");
    expect_zero_is_canonical(BigInt(0) / BigInt(5), "zero quotient");

    expect_throws<std::domain_error>(
        [] { (void)(BigInt(1) / BigInt(0)); }, "division by zero"
    );
    expect_throws<std::domain_error>(
        [] { (void)(BigInt(1) % BigInt(0)); }, "modulo by zero"
    );
    expect_throws<std::domain_error>(
        [] { (void)BigInt::divmod(BigInt(1), BigInt(0)); }, "divmod by zero"
    );
    expect_throws<std::domain_error>(
        [] { BigInt value(1); value /= BigInt(0); }, "compound division by zero"
    );

    const BigInt dividend =
        BigInt("123456789012345678901234567890123456789012345678901234567890");
    const BigInt divisor = BigInt("98765432109876543210987654321");
    const auto [big_q, big_r] = BigInt::divmod(dividend, divisor);
    expect_equal(big_q * divisor + big_r, dividend, "a = q*b + r");
    expect(big_r.abs() < divisor.abs(), "remainder magnitude bound");

    const BigInt all_ones_8 = BigInt::from_limbs(
        std::vector<BigInt::Limb>(8, 0xFFFFFFFFU)
    );
    const BigInt all_ones_4 = BigInt::from_limbs(
        std::vector<BigInt::Limb>(4, 0xFFFFFFFFU)
    );
    const auto [ones_q, ones_r] = BigInt::divmod(all_ones_8, all_ones_4);
    expect_equal(ones_q * all_ones_4 + ones_r, all_ones_8,
                 "all-ones division identity");
    expect(ones_r.abs() < all_ones_4, "all-ones remainder bound");
    expect_string(
        ones_q,
        "340282366920938463463374607431768211457",
        "all-ones quotient"
    );

    expect_throws<std::domain_error>(
        [] { BigInt value(1); value.divide_small(0); },
        "small division by zero"
    );
    expect_throws<std::domain_error>(
        [] { (void)BigInt(1).mod_small(0); }, "small modulo by zero"
    );

    // ------------------------------------------------------------------
    // Shifts
    // ------------------------------------------------------------------
    expect_string(BigInt(1) << 0, "1", "left shift zero");
    expect_string(BigInt(1) << 1, "2", "left shift one");
    expect_string(BigInt(1) << 31, "2147483648", "left shift 31");
    expect_string(BigInt(1) << 32, "4294967296", "left shift 32");
    expect_string(BigInt(1) << 33, "8589934592", "left shift 33");
    expect_string(BigInt(1) << 64, "18446744073709551616",
                  "left shift 64");
    expect_string(BigInt(-3) << 4, "-48", "negative left shift");

    expect_string(BigInt(1) >> 1, "0", "right shift to zero");
    expect_string(BigInt(-1) >> 1, "-1", "negative right shift floor");
    expect_string(BigInt(-7) >> 1, "-4", "negative odd right shift");
    expect_string(BigInt(-8) >> 1, "-4", "negative even right shift");
    expect_string(BigInt(-7) >> 3, "-1", "negative right shift to -1");
    expect_string(
        BigInt("-18446744073709551616") >> 63,
        "-2",
        "large negative right shift"
    );
    expect_string(BigInt(0) >> 100, "0", "zero right shift");
    expect_string(BigInt(0) << 100, "0", "zero left shift");

    for (const BigInt& value : {
            BigInt(1), BigInt(12345), BigInt(10).pow(50),
            BigInt(std::numeric_limits<std::uint64_t>::max())}) {
        for (const std::size_t shift : {0U, 1U, 31U, 32U, 33U, 64U, 129U})
            expect_equal((value << shift) >> shift, value,
                         "positive shift round trip");
    }

    // ------------------------------------------------------------------
    // Small-integer operations
    // ------------------------------------------------------------------
    expect_string(BigInt(0).add_small(5), "5", "add small to zero");
    expect_string(BigInt(-5).add_small(3), "-2", "add small across sign");
    expect_string(BigInt(-3).add_small(5), "2", "add small flips sign");
    expect_string(BigInt(-3).add_small(3), "0", "add small cancels");
    expect_string(BigInt(-5).subtract_small(3), "-8",
                  "subtract small keeps negative");
    expect_string(BigInt(3).subtract_small(5), "-2",
                  "subtract small flips sign");
    expect_string(BigInt(3).subtract_small(3), "0",
                  "subtract small cancels");
    expect_string(
        BigInt(std::numeric_limits<std::uint64_t>::max()).add_small(1),
        "18446744073709551616",
        "add small carry"
    );
    expect_string(
        BigInt("18446744073709551616").subtract_small(1),
        "18446744073709551615",
        "subtract small borrow"
    );
    expect_string(BigInt(-7).multiply_small(0), "0",
                  "multiply small zero");
    expect_string(BigInt(-7).multiply_small(3), "-21",
                  "multiply small negative");
    expect_string(
        BigInt(std::numeric_limits<std::uint64_t>::max())
            .multiply_small(std::numeric_limits<std::uint32_t>::max()),
        "79228162495817593515539431425",
        "multiply small max carry"
    );

    {
        BigInt value(-100);
        const std::uint32_t remainder = value.divide_small(7);
        expect_string(value, "-14", "divide small negative quotient");
        expect(remainder == 2, "divide small remainder");
    }
    expect(BigInt(-100).mod_small(7) == 2, "mod small magnitude remainder");
    expect(BigInt(0).mod_small(7) == 0, "mod small zero");

    // ------------------------------------------------------------------
    // Bit inspection
    // ------------------------------------------------------------------
    expect(BigInt(0).bit_length() == 0, "bit length zero");
    expect(BigInt(1).bit_length() == 1, "bit length one");
    expect(BigInt(2).bit_length() == 2, "bit length two");
    expect(BigInt(255).bit_length() == 8, "bit length 255");
    expect(BigInt(256).bit_length() == 9, "bit length 256");
    expect(BigInt(-256).bit_length() == 9, "bit length negative");
    expect(BigInt(0).trailing_zero_count() == 0, "tz zero");
    expect(BigInt(1).trailing_zero_count() == 0, "tz one");
    expect(BigInt(8).trailing_zero_count() == 3, "tz eight");
    expect(BigInt(12).trailing_zero_count() == 2, "tz twelve");
    expect(BigInt(1ULL << 63).trailing_zero_count() == 63, "tz high bit");
    expect(BigInt(5).bit(0), "bit 0");
    expect(!BigInt(5).bit(1), "bit 1");
    expect(BigInt(5).bit(2), "bit 2");
    expect(!BigInt(5).bit(3), "bit beyond magnitude");
    expect(BigInt(-5).bit(2), "negative bit uses magnitude");
    expect(!BigInt(-5).bit(1), "negative bit 1 uses magnitude");

    // ------------------------------------------------------------------
    // Exponentiation and integer square root
    // ------------------------------------------------------------------
    expect_string(BigInt(0).pow(0), "1", "zero to zero");
    expect_string(BigInt(0).pow(5), "0", "zero power");
    expect_string(BigInt(1).pow(1000), "1", "one power");
    expect_string(BigInt(-1).pow(1000), "1", "negative one even power");
    expect_string(BigInt(-1).pow(1001), "-1", "negative one odd power");
    expect_string(
        BigInt(2).pow(100),
        "1267650600228229401496703205376",
        "two to the hundred"
    );
    expect_string(BigInt(-3).pow(3), "-27", "negative base odd power");

    for (const std::uint64_t value : {0ULL, 1ULL, 2ULL, 3ULL, 4ULL,
                                      15ULL, 16ULL, 17ULL, 255ULL,
                                      256ULL, 257ULL}) {
        const BigInt root = BigInt(value).isqrt();
        expect(root * root <= BigInt(value), "isqrt lower bound");
        expect((root + BigInt(1)) * (root + BigInt(1)) > BigInt(value),
               "isqrt upper bound");
    }

    const BigInt square =
        BigInt("123456789012345678901234567890").pow(2);
    expect_equal(square.isqrt(),
                 BigInt("123456789012345678901234567890"),
                 "isqrt perfect square");
    const BigInt non_square = square - BigInt(1);
    expect_equal(non_square.isqrt(),
                 BigInt("123456789012345678901234567889"),
                 "isqrt below perfect square");
    expect_throws<std::domain_error>(
        [] { (void)BigInt(-1).isqrt(); }, "isqrt negative"
    );

    // ------------------------------------------------------------------
    // Fixed-width conversions
    // ------------------------------------------------------------------
    expect(BigInt(0).to_int64() == 0, "to_int64 zero");
    expect(BigInt(-42).to_int64() == -42, "to_int64 negative");
    expect(
        BigInt(std::numeric_limits<std::int64_t>::min()).to_int64()
            == std::numeric_limits<std::int64_t>::min(),
        "to_int64 min"
    );
    expect(
        BigInt(std::numeric_limits<std::int64_t>::max()).to_int64()
            == std::numeric_limits<std::int64_t>::max(),
        "to_int64 max"
    );
    expect(
        BigInt(std::numeric_limits<std::uint64_t>::max()).to_uint64()
            == std::numeric_limits<std::uint64_t>::max(),
        "to_uint64 max"
    );

    expect_throws<std::overflow_error>(
        [] { (void)BigInt("9223372036854775808").to_int64(); },
        "to_int64 overflow"
    );
    expect_throws<std::overflow_error>(
        [] { (void)BigInt("-9223372036854775809").to_int64(); },
        "to_int64 negative overflow"
    );
    expect_throws<std::overflow_error>(
        [] { (void)BigInt("-1").to_uint64(); },
        "to_uint64 negative"
    );
    expect_throws<std::overflow_error>(
        [] { (void)BigInt("18446744073709551616").to_uint64(); },
        "to_uint64 overflow"
    );
    expect_throws<std::overflow_error>(
        [] { (void)BigInt(2).pow(200).to_int64(); },
        "to_int64 many limbs"
    );

    // ------------------------------------------------------------------
    // from_limbs and invariants
    // ------------------------------------------------------------------
    expect_string(BigInt::from_limbs({}), "0", "from_limbs empty");
    expect_string(BigInt::from_limbs({0, 0, 0}), "0",
                  "from_limbs zero limbs");
    expect_string(BigInt::from_limbs({123}), "123", "from_limbs one");
    expect_string(
        BigInt::from_limbs({0xFFFFFFFFU, 1}),
        "8589934591",
        "from_limbs two"
    );
    expect_string(
        BigInt::from_limbs({123, 0, 0, 0}),
        "123",
        "from_limbs leading zeros"
    );

    for (const BigInt& value : {
            BigInt(0), BigInt(-1), BigInt(1),
            BigInt(0) - BigInt(0),
            BigInt(0) * BigInt(0),
            BigInt(-5) + BigInt(5),
            BigInt(0) >> 10,
            BigInt(-7) >> 100}) {
        expect_zero_is_canonical(value, "invariant sweep");
    }

    std::cout << "All " << checks << " BigInt unit checks passed.\n";
    return 0;
}
