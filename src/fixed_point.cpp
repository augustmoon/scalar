#include "fixed_point.hpp"

#include <stdexcept>
#include <utility>

FixedPoint::FixedPoint(BigInt raw, std::size_t precision)
    : raw_(std::move(raw)), precision_(precision) {}

BigInt FixedPoint::scale() const {
    return BigInt(10).pow(static_cast<std::uint64_t>(precision_));
}

FixedPoint FixedPoint::from_integer(const BigInt& value, std::size_t precision) {
    return FixedPoint(value * BigInt(10).pow(static_cast<std::uint64_t>(precision)), precision);
}

FixedPoint FixedPoint::parse(std::string_view text, std::size_t precision) {
    if (text.empty()) throw std::invalid_argument("empty fixed-point value");
    bool negative = false;
    std::size_t pos = 0;
    if (text[pos] == '+' || text[pos] == '-') {
        negative = text[pos] == '-';
        if (++pos == text.size()) throw std::invalid_argument("invalid fixed-point value");
    }
    const std::size_t dot = text.find('.', pos);
    const std::size_t whole_end = dot == std::string_view::npos ? text.size() : dot;
    if (whole_end == pos) throw std::invalid_argument("missing integer part");
    std::string digits(text.substr(pos, whole_end - pos));
    std::size_t fractional = 0;
    if (dot != std::string_view::npos) {
        fractional = text.size() - dot - 1;
        if (fractional == 0 || fractional > precision)
            throw std::invalid_argument("invalid fixed-point fractional precision");
        digits.append(text.substr(dot + 1));
    }
    for (char c : digits)
        if (c < '0' || c > '9') throw std::invalid_argument("invalid fixed-point digit");
    digits.append(precision - fractional, '0');
    BigInt raw(digits);
    if (negative) raw.negate();
    return FixedPoint(std::move(raw), precision);
}

std::string FixedPoint::to_string(bool trim) const {
    BigInt mag = raw_.abs();
    std::string digits = mag.to_string();
    if (precision_ == 0) return raw_.is_negative() ? "-" + digits : digits;
    if (digits.size() <= precision_)
        digits.insert(0, precision_ + 1 - digits.size(), '0');
    const std::size_t split = digits.size() - precision_;
    std::string result = digits.substr(0, split) + "." + digits.substr(split);
    if (trim) {
        while (result.back() == '0') result.pop_back();
        if (result.back() == '.') result.pop_back();
    }
    if (raw_.is_negative()) result.insert(result.begin(), '-');
    return result;
}

FixedPoint FixedPoint::rounded(std::size_t target_precision, RoundingMode mode) const {
    if (target_precision > precision_)
        throw std::invalid_argument("cannot round to greater fixed-point precision");
    if (target_precision == precision_) return *this;
    const BigInt divisor=BigInt(10).pow(static_cast<std::uint64_t>(precision_-target_precision));
    auto [quotient,remainder]=BigInt::divmod(raw_,divisor);
    if (mode==RoundingMode::NearestTiesAwayFromZero &&
        (remainder.abs()*BigInt(2) >= divisor)) {
        if (raw_.is_negative()) quotient.subtract_small(1);
        else quotient.add_small(1);
    }
    return FixedPoint(std::move(quotient),target_precision);
}

void FixedPoint::require_same_precision(const FixedPoint& a, const FixedPoint& b) {
    if (a.precision_ != b.precision_)
        throw std::invalid_argument("fixed-point precision mismatch");
}

FixedPoint operator+(const FixedPoint& a, const FixedPoint& b) {
    FixedPoint::require_same_precision(a,b); return {a.raw_+b.raw_, a.precision_};
}
FixedPoint operator-(const FixedPoint& a, const FixedPoint& b) {
    FixedPoint::require_same_precision(a,b); return {a.raw_-b.raw_, a.precision_};
}
FixedPoint operator*(const FixedPoint& a, const FixedPoint& b) {
    FixedPoint::require_same_precision(a,b); return {a.raw_*b.raw_/a.scale(), a.precision_};
}
FixedPoint operator/(const FixedPoint& a, const FixedPoint& b) {
    FixedPoint::require_same_precision(a,b);
    if (b.raw_.is_zero()) throw std::domain_error("fixed-point division by zero");
    return {a.raw_*a.scale()/b.raw_, a.precision_};
}

FixedPoint FixedPoint::isqrt() const {
    if (raw_.is_negative()) throw std::domain_error("square root of negative fixed-point value");
    return FixedPoint((raw_*scale()).isqrt(), precision_);
}
