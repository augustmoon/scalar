#pragma once

#include "bigint.hpp"

#include <cstddef>
#include <string>
#include <string_view>

/** Decimal fixed-point value stored as raw / 10^precision. */
class FixedPoint {
public:
    enum class RoundingMode { TowardZero, NearestTiesAwayFromZero };
    FixedPoint(BigInt raw, std::size_t precision);

    static FixedPoint from_integer(const BigInt& value, std::size_t precision);
    static FixedPoint parse(std::string_view text, std::size_t precision);

    const BigInt& raw() const noexcept { return raw_; }
    std::size_t precision() const noexcept { return precision_; }
    std::string to_string(bool trim_trailing_zeroes = false) const;
    FixedPoint rounded(std::size_t target_precision, RoundingMode mode) const;
    FixedPoint isqrt() const;

    friend FixedPoint operator+(const FixedPoint& a, const FixedPoint& b);
    friend FixedPoint operator-(const FixedPoint& a, const FixedPoint& b);
    friend FixedPoint operator*(const FixedPoint& a, const FixedPoint& b);
    friend FixedPoint operator/(const FixedPoint& a, const FixedPoint& b);

private:
    BigInt raw_;
    std::size_t precision_;
    BigInt scale() const;
    static void require_same_precision(const FixedPoint&, const FixedPoint&);
};
