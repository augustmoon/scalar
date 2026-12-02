
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <cstddef>

class BigInt {
public:
    using Limb = std::uint32_t;

    BigInt() = default;
    BigInt(std::int64_t value);

    bool is_zero() const noexcept;
    bool is_negative() const noexcept;

    std::string to_string() const;

    BigInt& operator+=(const BigInt& rhs);
    BigInt& operator-=(const BigInt& rhs);
    BigInt& operator*=(const BigInt& rhs);

    friend BigInt operator+(const BigInt& a, const BigInt& b);
    friend BigInt operator-(const BigInt& a, const BigInt& b);
    friend BigInt operator*(const BigInt& a, const BigInt& b);

    friend int compare(const BigInt& a, const BigInt& b) noexcept;

    friend bool operator==(const BigInt& a, const BigInt& b) noexcept;
    friend bool operator!=(const BigInt& a, const BigInt& b) noexcept;
    friend bool operator<(const BigInt& a, const BigInt& b) noexcept;
    friend bool operator>(const BigInt& a, const BigInt& b) noexcept;
    friend bool operator<=(const BigInt& a, const BigInt& b) noexcept;
    friend bool operator>=(const BigInt& a, const BigInt& b) noexcept;

    static BigInt from_limbs(std::vector<Limb> limbs);

private:
    std::vector<Limb> limbs_;
    bool negative_ = false;

    void normalize() noexcept;

    static int compare_magnitude(
        const BigInt& a,
        const BigInt& b
    ) noexcept;

    static BigInt add_magnitude(
        const BigInt& a,
        const BigInt& b
    );

    static BigInt subtract_magnitude(
        const BigInt& larger,
        const BigInt& smaller
    );

    static BigInt schoolbook_multiply(
        const BigInt& a,
        const BigInt& b
    );

    static BigInt karatsuba_multiply(
        const BigInt& a,
        const BigInt& b
    );

    static BigInt lower_limbs(
        const BigInt& value,
        std::size_t count
    );

    static BigInt upper_limbs(
        const BigInt& value,
        std::size_t count
    );

    static BigInt shift_limbs(
        const BigInt& value,
        std::size_t count
    );
};
