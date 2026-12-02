
#include "bigint.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <cstdint>
#include <utility>

namespace {

constexpr std::uint64_t LIMB_MASK = 0xFFFFFFFFULL;
#ifndef BIGINT_KARATSUBA_THRESHOLD
#define BIGINT_KARATSUBA_THRESHOLD 96
#endif

constexpr std::size_t KARATSUBA_THRESHOLD =
    BIGINT_KARATSUBA_THRESHOLD;

std::uint64_t magnitude_of(std::int64_t value) {
    if (value >= 0)
        return static_cast<std::uint64_t>(value);

    return static_cast<std::uint64_t>(-(value + 1)) + 1;
}

} // namespace

BigInt::BigInt(std::int64_t value) {
    std::uint64_t magnitude = magnitude_of(value);

    if (magnitude != 0) {
        limbs_.push_back(
            static_cast<Limb>(magnitude & LIMB_MASK)
        );

        Limb high = static_cast<Limb>(magnitude >> 32);

        if (high != 0)
            limbs_.push_back(high);
    }

    negative_ = value < 0 && magnitude != 0;
}

bool BigInt::is_zero() const noexcept {
    return limbs_.empty();
}

bool BigInt::is_negative() const noexcept {
    return negative_;
}

void BigInt::normalize() noexcept {
    while (!limbs_.empty() && limbs_.back() == 0)
        limbs_.pop_back();

    if (limbs_.empty())
        negative_ = false;
}

int BigInt::compare_magnitude(
    const BigInt& a,
    const BigInt& b
) noexcept {
    if (a.limbs_.size() != b.limbs_.size())
        return a.limbs_.size() < b.limbs_.size() ? -1 : 1;

    for (std::size_t i = a.limbs_.size(); i-- > 0;) {
        if (a.limbs_[i] != b.limbs_[i])
            return a.limbs_[i] < b.limbs_[i] ? -1 : 1;
    }

    return 0;
}

int compare(const BigInt& a, const BigInt& b) noexcept {
    if (a.negative_ != b.negative_)
        return a.negative_ ? -1 : 1;

    int result = BigInt::compare_magnitude(a, b);

    return a.negative_ ? -result : result;
}

BigInt BigInt::add_magnitude(
    const BigInt& a,
    const BigInt& b
) {
    BigInt result;

    const std::size_t count = std::max(
        a.limbs_.size(),
        b.limbs_.size()
    );

    result.limbs_.resize(count);

    std::uint64_t carry = 0;

    for (std::size_t i = 0; i < count; ++i) {
        const std::uint64_t av =
            i < a.limbs_.size() ? a.limbs_[i] : 0;

        const std::uint64_t bv =
            i < b.limbs_.size() ? b.limbs_[i] : 0;

        const std::uint64_t sum = av + bv + carry;

        result.limbs_[i] = static_cast<Limb>(sum & LIMB_MASK);
        carry = sum >> 32;
    }

    if (carry)
        result.limbs_.push_back(static_cast<Limb>(carry));

    return result;
}

BigInt BigInt::subtract_magnitude(
    const BigInt& larger,
    const BigInt& smaller
) {
    BigInt result;
    result.limbs_.resize(larger.limbs_.size());

    std::uint64_t borrow = 0;

    for (std::size_t i = 0; i < larger.limbs_.size(); ++i) {
        const std::uint64_t a = larger.limbs_[i];

        const std::uint64_t b =
            (i < smaller.limbs_.size()
                ? smaller.limbs_[i] : 0) + borrow;

        result.limbs_[i] = static_cast<Limb>(a - b);
        borrow = a < b ? 1 : 0;
    }

    result.normalize();
    return result;
}

BigInt operator+(const BigInt& a, const BigInt& b) {
    if (a.negative_ == b.negative_) {
        BigInt result = BigInt::add_magnitude(a, b);
        result.negative_ = a.negative_;
        result.normalize();
        return result;
    }

    const int cmp = BigInt::compare_magnitude(a, b);

    if (cmp == 0)
        return BigInt{};

    BigInt result = cmp > 0
        ? BigInt::subtract_magnitude(a, b)
        : BigInt::subtract_magnitude(b, a);

    result.negative_ = cmp > 0 ? a.negative_ : b.negative_;
    result.normalize();

    return result;
}

BigInt operator-(const BigInt& a, const BigInt& b) {
    BigInt negated = b;

    if (!negated.is_zero())
        negated.negative_ = !negated.negative_;

    return a + negated;
}

BigInt& BigInt::operator+=(const BigInt& rhs) {
    *this = *this + rhs;
    return *this;
}

BigInt& BigInt::operator-=(const BigInt& rhs) {
    *this = *this - rhs;
    return *this;
}

bool operator==(const BigInt& a, const BigInt& b) noexcept {
    return a.negative_ == b.negative_
        && a.limbs_ == b.limbs_;
}

bool operator!=(const BigInt& a, const BigInt& b) noexcept {
    return !(a == b);
}

bool operator<(const BigInt& a, const BigInt& b) noexcept {
    return compare(a, b) < 0;
}

bool operator>(const BigInt& a, const BigInt& b) noexcept {
    return compare(a, b) > 0;
}

bool operator<=(const BigInt& a, const BigInt& b) noexcept {
    return compare(a, b) <= 0;
}

bool operator>=(const BigInt& a, const BigInt& b) noexcept {
    return compare(a, b) >= 0;
}

// Shift a magnitude left by a number of 32-bit limbs.
BigInt BigInt::shift_limbs(
    const BigInt& value,
    std::size_t count
) {
    BigInt result;

    if (value.is_zero())
        return result;

    result.limbs_.resize(count, 0);

    result.limbs_.insert(
        result.limbs_.end(),
        value.limbs_.begin(),
        value.limbs_.end()
    );

    return result;
}

BigInt BigInt::lower_limbs(
    const BigInt& value,
    std::size_t count
) {
    BigInt result;

    count = std::min(count, value.limbs_.size());

    result.limbs_.assign(
        value.limbs_.begin(),
        value.limbs_.begin() + count
    );

    result.normalize();
    return result;
}

BigInt BigInt::upper_limbs(
    const BigInt& value,
    std::size_t count
) {
    BigInt result;

    if (count >= value.limbs_.size())
        return result;

    result.limbs_.assign(
        value.limbs_.begin() + count,
        value.limbs_.end()
    );

    result.normalize();
    return result;
}

// Small-operand multiplication used as Karatsuba's base case.
BigInt BigInt::schoolbook_multiply(
    const BigInt& a,
    const BigInt& b
) {
    BigInt result;

    if (a.is_zero() || b.is_zero())
        return result;

    const std::size_t n = a.limbs_.size();
    const std::size_t m = b.limbs_.size();

    result.limbs_.assign(n + m, 0);

    for (std::size_t i = 0; i < n; ++i) {
        std::uint64_t carry = 0;

        for (std::size_t j = 0; j < m; ++j) {
            const std::uint64_t current =
                static_cast<std::uint64_t>(a.limbs_[i])
                * b.limbs_[j]
                + result.limbs_[i + j]
                + carry;

            result.limbs_[i + j] =
                static_cast<Limb>(current & LIMB_MASK);

            carry = current >> 32;
        }

        result.limbs_[i + m] = static_cast<Limb>(carry);
    }

    result.normalize();
    return result;
}

BigInt BigInt::karatsuba_multiply(
    const BigInt& a,
    const BigInt& b
) {
    if (a.is_zero() || b.is_zero())
        return BigInt{};

    const std::size_t n = std::max(
        a.limbs_.size(),
        b.limbs_.size()
    );

    if (n <= KARATSUBA_THRESHOLD)
        return schoolbook_multiply(a, b);

    const std::size_t split = n / 2;

    const BigInt a0 = lower_limbs(a, split);
    const BigInt a1 = upper_limbs(a, split);

    const BigInt b0 = lower_limbs(b, split);
    const BigInt b1 = upper_limbs(b, split);

    const BigInt z0 = karatsuba_multiply(a0, b0);
    const BigInt z2 = karatsuba_multiply(a1, b1);

    BigInt z1 = karatsuba_multiply(a0 + a1, b0 + b1);

    z1 -= z0;
    z1 -= z2;

    BigInt result =
        z0
        + shift_limbs(z1, split)
        + shift_limbs(z2, split * 2);

    result.normalize();
    return result;
}

BigInt operator*(const BigInt& a, const BigInt& b) {
    BigInt result = BigInt::karatsuba_multiply(a, b);

    result.negative_ =
        !result.is_zero() && (a.negative_ != b.negative_);

    return result;
}

BigInt& BigInt::operator*=(const BigInt& rhs) {
    *this = *this * rhs;
    return *this;
}

BigInt BigInt::from_limbs(std::vector<Limb> limbs) {
    BigInt result;
    result.limbs_ = std::move(limbs);
    result.normalize();
    return result;
}

std::string BigInt::to_string() const {
    if (is_zero())
        return "0";

    std::vector<Limb> work = limbs_;
    std::vector<std::uint32_t> chunks;

    while (!work.empty()) {
        std::uint64_t remainder = 0;

        for (std::size_t i = work.size(); i-- > 0;) {
            const std::uint64_t current =
                (remainder << 32) | work[i];

            work[i] = static_cast<Limb>(
                current / 1'000'000'000ULL
            );

            remainder = current % 1'000'000'000ULL;
        }

        chunks.push_back(static_cast<std::uint32_t>(remainder));

        while (!work.empty() && work.back() == 0)
            work.pop_back();
    }

    std::ostringstream out;

    if (negative_)
        out << '-';

    out << chunks.back();

    for (std::size_t i = chunks.size() - 1; i-- > 0;) {
        out << std::setw(9)
            << std::setfill('0')
            << chunks[i];
    }

    return out.str();
}
