#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <tuple>
#include <utility>
#include <vector>

/**
 * Arbitrary-precision signed integer.
 *
 * Representation
 * --------------
 *   value = (-1)^negative * sum(limbs[i] * 2^(32*i))
 *
 * `limbs_` is little-endian, base 2^32.  The following invariants are
 * maintained by every operation:
 *
 *   1. Zero has exactly one representation: no limbs, negative == false.
 *   2. Zero is never negative.
 *   3. A non-zero value has no most-significant zero limb.
 *   4. Every limb is a valid uint32_t.
 *   5. Arithmetic results are normalized before being returned.
 *   6. Zero/negative operands have defined behaviour for every public
 *      operation (documented below where it is not obvious).
 *
 * Signed division uses truncation toward zero:
 *
 *   a = q*b + r,   |r| < |b|,   sign(r) is the sign of a (or zero).
 *
 * Division by zero throws std::domain_error.
 */
class BigInt {
public:
    using Limb = std::uint32_t;

    BigInt() = default;

    /**
     * Construct from any standard integral type up to 64 bits.
     * Both signed and unsigned 64-bit values are supported exactly,
     * including std::numeric_limits<std::int64_t>::min().
     */
    template <std::integral T>
        requires (sizeof(T) <= sizeof(std::uint64_t))
    BigInt(T value) {
        if constexpr (std::is_signed_v<T>) {
            assign_signed(static_cast<std::int64_t>(value));
        } else {
            assign_unsigned(static_cast<std::uint64_t>(value));
        }
    }

    /**
     * Parse a strict decimal integer.
     *
     * Accepts an optional leading '+' or '-', followed by one or more
     * decimal digits.  Leading zeroes are accepted.  Whitespace and any
     * other character are rejected with std::invalid_argument.
     */
    explicit BigInt(std::string_view decimal);

    BigInt(const BigInt&) = default;
    BigInt(BigInt&&) noexcept = default;
    BigInt& operator=(const BigInt&) = default;
    BigInt& operator=(BigInt&&) noexcept = default;
    ~BigInt() = default;

    bool is_zero() const noexcept;
    bool is_negative() const noexcept;
    bool is_positive() const noexcept;

    /** Number of significant base-2^32 limbs (zero has 0). */
    std::size_t limb_count() const noexcept;

    /** Read-only little-endian magnitude limbs, for internal algorithms. */
    const std::vector<Limb>& magnitude_limbs() const noexcept;

    /** Number of significant bits (zero has 0). */
    std::size_t bit_length() const noexcept;

    /**
     * Number of trailing zero bits in the magnitude (zero has 0).
     * For example 12 -> 2, 1 -> 0, 0 -> 0.
     */
    std::size_t trailing_zero_count() const noexcept;

    /**
     * Magnitude bit access.  `bit(i)` ignores the sign; it is the i-th
     * bit of |value|.  Bits beyond the magnitude return false.
     */
    bool bit(std::size_t index) const noexcept;

    /** Absolute value (copy). */
    BigInt abs() const;

    /** Unary negation.  Zero remains zero and is never negative. */
    BigInt operator-() const;

    /** Flips the sign in place; zero remains canonical. */
    BigInt& negate() noexcept;

    /**
     * Arithmetic right shift semantics:
     *   value << n  ==  value * 2^n
     *   value >> n  ==  floor(value / 2^n)
     *
     * The latter matches a two's-complement arithmetic shift: for a
     * negative value with discarded non-zero bits the result is one
     * smaller than truncation toward zero.
     */
    BigInt& operator<<=(std::size_t bits);
    BigInt& operator>>=(std::size_t bits);

    friend BigInt operator<<(BigInt value, std::size_t bits);
    friend BigInt operator>>(BigInt value, std::size_t bits);

    BigInt& operator+=(const BigInt& rhs);
    BigInt& operator-=(const BigInt& rhs);
    BigInt& operator*=(const BigInt& rhs);
    BigInt& operator/=(const BigInt& rhs);
    BigInt& operator%=(const BigInt& rhs);

    friend BigInt operator+(const BigInt& a, const BigInt& b);
    friend BigInt operator-(const BigInt& a, const BigInt& b);
    friend BigInt operator*(const BigInt& a, const BigInt& b);
    friend BigInt operator/(const BigInt& a, const BigInt& b);
    friend BigInt operator%(const BigInt& a, const BigInt& b);

    /** Truncating division with remainder; throws on a zero divisor. */
    static std::pair<BigInt, BigInt> divmod(
        const BigInt& dividend,
        const BigInt& divisor
    );

    /** Three-way comparison: -1, 0, or +1. */
    int compare(const BigInt& other) const noexcept;

    friend int compare(const BigInt& a, const BigInt& b) noexcept {
        return a.compare(b);
    }

    friend bool operator==(const BigInt& a, const BigInt& b) noexcept;
    friend bool operator!=(const BigInt& a, const BigInt& b) noexcept;
    friend bool operator<(const BigInt& a, const BigInt& b) noexcept;
    friend bool operator>(const BigInt& a, const BigInt& b) noexcept;
    friend bool operator<=(const BigInt& a, const BigInt& b) noexcept;
    friend bool operator>=(const BigInt& a, const BigInt& b) noexcept;

    /**
     * Small-integer operations that avoid constructing a temporary BigInt.
     * The values are mathematically added/subtracted/multiplied/divided,
     * respecting the current sign.
     */
    BigInt& add_small(std::uint32_t value);
    BigInt& subtract_small(std::uint32_t value);
    BigInt& multiply_small(std::uint32_t value);

    /**
     * Divide the magnitude in place by `divisor` and return the remainder.
     * Throws std::domain_error when divisor == 0.
     */
    std::uint32_t divide_small(std::uint32_t divisor);

    /** Remainder of the magnitude modulo `divisor` (no mutation). */
    std::uint32_t mod_small(std::uint32_t divisor) const;

    /**
     * Exponentiation by squaring.  The exponent is non-negative by type.
     * pow(0) == 1 for every base, including zero.
     */
    BigInt pow(std::uint64_t exponent) const;

    /**
     * Floor integer square root: largest r with r^2 <= value.
     * Throws std::domain_error for negative values.
     */
    BigInt isqrt() const;

    /** Greatest common divisor, always non-negative. */
    static BigInt gcd(BigInt a, BigInt b);

    /** Return (g, x, y) such that a*x + b*y == g == gcd(a,b). */
    static std::tuple<BigInt, BigInt, BigInt> extended_gcd(
        const BigInt& a, const BigInt& b
    );

    /** Modular exponentiation for exponent >= 0 and modulus > 0. */
    static BigInt mod_pow(BigInt base, const BigInt& exponent,
                          const BigInt& modulus);

    /**
     * Explicit fixed-width conversions.  Throws std::overflow_error when
     * the value does not fit in the requested type.
     */
    std::int64_t to_int64() const;
    std::uint64_t to_uint64() const;

    /**
     * Construct from raw little-endian limbs.  Leading zero limbs are
     * accepted and normalized away; the value is non-negative.
     */
    static BigInt from_limbs(std::vector<Limb> limbs);

    /** Canonical decimal representation with a leading '-' if negative. */
    std::string to_string() const;

private:
    std::vector<Limb> limbs_;
    bool negative_ = false;

    void normalize() noexcept;

    void assign_signed(std::int64_t value);
    void assign_unsigned(std::uint64_t value);
};

#ifdef BIGINT_ENABLE_MUL_STATS
/**
 * Optional multiplication instrumentation, compiled in only when
 * BIGINT_ENABLE_MUL_STATS is defined.  Used by the allocation/profile
 * tooling; never enabled in production builds.
 */
struct BigIntMulStats {
    std::uint64_t top_level_calls = 0;
    std::uint64_t recursive_calls = 0;
    std::uint64_t schoolbook_calls = 0;
    std::uint64_t karatsuba_calls = 0;
    std::uint64_t chunked_calls = 0;
    std::uint64_t toom_calls = 0;
    std::uint64_t ntt_calls = 0;
    std::uint64_t max_depth = 0;
};

BigIntMulStats bigint_mul_stats() noexcept;
void bigint_reset_mul_stats() noexcept;
#endif
