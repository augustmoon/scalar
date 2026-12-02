#include "bigint.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace {

int passed = 0;

std::vector<BigInt::Limb> normalized(std::vector<BigInt::Limb> limbs) {
    while (!limbs.empty() && limbs.back() == 0)
        limbs.pop_back();
    return limbs;
}

std::vector<BigInt::Limb> reference_multiply(
    const std::vector<BigInt::Limb>& left,
    const std::vector<BigInt::Limb>& right
) {
    const std::vector<BigInt::Limb> a = normalized(left);
    const std::vector<BigInt::Limb> b = normalized(right);

    if (a.empty() || b.empty())
        return {};

    std::vector<BigInt::Limb> result(a.size() + b.size(), 0);

    for (std::size_t i = 0; i < a.size(); ++i) {
        std::uint64_t carry = 0;

        for (std::size_t j = 0; j < b.size(); ++j) {
            const std::uint64_t current =
                static_cast<std::uint64_t>(a[i]) * b[j]
                + result[i + j]
                + carry;

            result[i + j] = static_cast<BigInt::Limb>(current & 0xFFFFFFFFULL);
            carry = current >> 32;
        }

        result[i + b.size()] = static_cast<BigInt::Limb>(carry);
    }

    return normalized(std::move(result));
}

[[noreturn]] void fail(const std::string& message) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
}

void expect_equal(const BigInt& actual, const BigInt& expected, const std::string& message) {
    if (actual != expected)
        fail(message);
    ++passed;
}

void expect_product(
    const std::vector<BigInt::Limb>& left,
    const std::vector<BigInt::Limb>& right,
    const std::string& message
) {
    const BigInt actual = BigInt::from_limbs(left) * BigInt::from_limbs(right);
    const BigInt expected = BigInt::from_limbs(reference_multiply(left, right));
    expect_equal(actual, expected, message);
}

std::vector<BigInt::Limb> random_limbs(std::size_t count, std::mt19937_64& rng) {
    std::vector<BigInt::Limb> limbs(count);

    for (auto& limb : limbs)
        limb = static_cast<BigInt::Limb>(rng());

    if (!limbs.empty())
        limbs.back() |= 0x80000000U;

    return limbs;
}

std::vector<BigInt::Limb> all_ones(std::size_t count) {
    return std::vector<BigInt::Limb>(count, 0xFFFFFFFFU);
}

// (B^n - 1)^2 = B^{2n} - 2 B^n + 1
// limbs: [1, 0..0, 0xFFFFFFFE, 0xFFFFFFFF..]
std::vector<BigInt::Limb> all_ones_square(std::size_t count) {
    if (count == 0)
        return {};

    std::vector<BigInt::Limb> limbs(count * 2, 0);
    limbs[0] = 1;
    limbs[count] = 0xFFFFFFFEU;

    for (std::size_t i = count + 1; i < limbs.size(); ++i)
        limbs[i] = 0xFFFFFFFFU;

    return normalized(std::move(limbs));
}

void check_signs(const BigInt& a, const BigInt& b, const std::string& message) {
    const BigInt product = a * b;
    const BigInt negative_a = BigInt(0) - a;
    const BigInt negative_b = BigInt(0) - b;

    expect_equal(negative_a * b, BigInt(0) - product, message + " (-a)*b");
    expect_equal(a * negative_b, BigInt(0) - product, message + " a*(-b)");
    expect_equal(negative_a * negative_b, product, message + " (-a)*(-b)");

    if (product.is_zero()) {
        if (product.is_negative())
            fail(message + " negative zero");
        ++passed;
    }
}

} // namespace

int main() {
    std::mt19937_64 rng(0x57A655E1ULL);

    expect_product({}, {}, "0 * 0");
    expect_product({}, {1, 2, 3}, "0 * n");
    expect_product({0, 0, 0}, {0xFFFFFFFFU, 0, 9}, "zero limbs * n");
    expect_product({0xFFFFFFFFU}, {0xFFFFFFFFU}, "max limb * max limb");

    const std::vector<BigInt::Limb> sparse = {1, 0, 0, 0xFFFFFFFFU, 0, 5, 0};
    expect_product(sparse, {0, 0, 7, 0, 0x80000000U}, "internal zeros");
    expect_equal(
        BigInt::from_limbs(sparse) * BigInt::from_limbs({9}),
        BigInt::from_limbs(normalized(sparse)) * BigInt(9),
        "leading zero limbs"
    );

    for (const std::size_t size : {1U, 2U, 31U, 32U, 95U, 96U, 97U, 128U,
                                   255U, 256U, 1024U, 4096U, 8192U, 16384U}) {
        const std::vector<BigInt::Limb> ones = all_ones(size);
        expect_equal(
            BigInt::from_limbs(ones) * BigInt::from_limbs(ones),
            BigInt::from_limbs(all_ones_square(size)),
            "all-ones square " + std::to_string(size)
        );
    }

    for (int trial = 0; trial < 300; ++trial) {
        const std::size_t left_count = rng() % 129;
        const std::size_t right_count = rng() % 129;
        expect_product(
            random_limbs(left_count, rng),
            random_limbs(right_count, rng),
            "random <=128 trial " + std::to_string(trial)
        );
    }

    for (int trial = 0; trial < 40; ++trial) {
        const std::size_t left_count = rng() % 513;
        const std::size_t right_count = rng() % 513;
        expect_product(
            random_limbs(left_count, rng),
            random_limbs(right_count, rng),
            "random <=512 trial " + std::to_string(trial)
        );
    }

    for (const auto [left_count, right_count] : {
            std::pair<std::size_t, std::size_t>{1, 16384},
            {16384, 2},
            {3, 5000},
            {95, 96},
            {96, 96},
            {96, 97},
            {97, 200},
            {1000, 2500},
            {2048, 2048},
            {4096, 1536},
        }) {
        expect_product(
            random_limbs(left_count, rng),
            random_limbs(right_count, rng),
            "sized " + std::to_string(left_count) + " x " + std::to_string(right_count)
        );
    }

    const std::vector<BigInt::Limb> alternating_a = [] {
        std::vector<BigInt::Limb> limbs(300);
        for (std::size_t i = 0; i < limbs.size(); ++i)
            limbs[i] = (i % 2 == 0) ? 0 : 0xFFFFFFFFU;
        limbs.back() = 0xFFFFFFFFU;
        return limbs;
    }();
    const std::vector<BigInt::Limb> alternating_b(180, 0xFFFFFFFFU);
    expect_product(alternating_a, alternating_b, "alternating and max limbs");

    for (const std::size_t size : {80U, 200U, 1000U}) {
        const BigInt a = BigInt::from_limbs(random_limbs(size, rng));
        const BigInt b = BigInt::from_limbs(random_limbs(size / 2 + 1, rng));
        const BigInt c = BigInt::from_limbs(random_limbs(size / 3 + 3, rng));
        expect_equal(a * (b + c), a * b + a * c, "distributive " + std::to_string(size));
        check_signs(a, b, "signs " + std::to_string(size));
    }

    for (const std::size_t size : {100U, 500U, 2000U, 8192U}) {
        const BigInt a = BigInt::from_limbs(random_limbs(size, rng));
        expect_equal(
            (a + BigInt(1)) * (a - BigInt(1)),
            a * a - BigInt(1),
            "(a+1)(a-1) at " + std::to_string(size)
        );
    }

    std::cout << "All " << passed << " BigInt stress checks passed.\n";
    return 0;
}
