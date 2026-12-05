#include "bigint.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <utility>
#include <vector>

#ifndef SCALAR_BENCH_ALGORITHM
#define SCALAR_BENCH_ALGORITHM "karatsuba"
#endif

using Clock = std::chrono::steady_clock;
using Limb = BigInt::Limb;

namespace {

struct Timings {
    double median_ns;
    double min_ns;
    double max_ns;
};

template <typename Function>
Timings time_function(Function&& function, int iterations, int samples) {
    function(); // warm-up

    std::vector<double> timings;
    timings.reserve(static_cast<std::size_t>(samples));

    for (int sample = 0; sample < samples; ++sample) {
        const auto start = Clock::now();

        for (int i = 0; i < iterations; ++i) {
            function();
            asm volatile("" : : "g"(&function) : "memory");
        }

        const auto stop = Clock::now();
        const double elapsed_ns = static_cast<double>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                stop - start
            ).count()
        );

        timings.push_back(elapsed_ns / iterations);
    }

    std::sort(timings.begin(), timings.end());

    return Timings{
        timings[timings.size() / 2],
        timings.front(),
        timings.back()
    };
}

int iterations_for(std::size_t limbs) {
    if (limbs <= 2)
        return 50000;
    if (limbs <= 8)
        return 20000;
    if (limbs <= 32)
        return 5000;
    if (limbs <= 128)
        return 500;
    if (limbs <= 512)
        return 100;
    if (limbs <= 2048)
        return 20;
    return 3;
}

int samples_for(std::size_t limbs) {
    return limbs <= 512 ? 7 : 5;
}

std::vector<Limb> dense_limbs(std::size_t count, std::mt19937_64& rng) {
    std::vector<Limb> limbs(count);

    for (auto& limb : limbs)
        limb = static_cast<Limb>(rng());

    if (!limbs.empty())
        limbs.back() |= 0x80000000U;

    return limbs;
}

std::vector<Limb> ones_limbs(std::size_t count) {
    return std::vector<Limb>(count, 0xFFFFFFFFU);
}

std::vector<Limb> sparse_limbs(std::size_t count, std::mt19937_64& rng) {
    std::vector<Limb> limbs(count, 0);

    for (std::size_t i = 0; i < count; i += 8)
        limbs[i] = static_cast<Limb>(rng()) | 1U;

    if (!limbs.empty())
        limbs.back() |= 0x80000000U;

    return limbs;
}

std::vector<Limb> alternating_limbs(std::size_t count) {
    std::vector<Limb> limbs(count);

    for (std::size_t i = 0; i < count; ++i)
        limbs[i] = (i % 2 == 0) ? 0xAAAAAAAAU : 0x55555555U;

    if (!limbs.empty())
        limbs.back() |= 0x80000000U;

    return limbs;
}

bool modular_check(const BigInt& a, const BigInt& b, const BigInt& product) {
    constexpr std::uint32_t primes[] = {
        1'000'000'007U, 998'244'353U, 2'147'483'647U
    };

    for (const std::uint32_t prime : primes) {
        const std::uint64_t left = a.mod_small(prime);
        const std::uint64_t right = b.mod_small(prime);
        const std::uint64_t expected = (left * right) % prime;
        const std::uint64_t actual = product.mod_small(prime);

        if (actual != expected)
            return false;
    }

    return true;
}

struct Case {
    std::string shape;
    BigInt a;
    BigInt b;
};

std::vector<Case> make_cases(std::size_t limbs, std::mt19937_64& rng) {
    std::vector<Case> cases;

    cases.push_back(Case{
        "dense_equal",
        BigInt::from_limbs(dense_limbs(limbs, rng)),
        BigInt::from_limbs(dense_limbs(limbs, rng))
    });

    cases.push_back(Case{
        "all_ones_equal",
        BigInt::from_limbs(ones_limbs(limbs)),
        BigInt::from_limbs(ones_limbs(limbs))
    });

    cases.push_back(Case{
        "sparse_equal",
        BigInt::from_limbs(sparse_limbs(limbs, rng)),
        BigInt::from_limbs(sparse_limbs(limbs, rng))
    });

    cases.push_back(Case{
        "alternating_equal",
        BigInt::from_limbs(alternating_limbs(limbs)),
        BigInt::from_limbs(alternating_limbs(limbs))
    });

    const std::size_t half = std::max<std::size_t>(1, limbs / 2);
    cases.push_back(Case{
        "unbalanced_half",
        BigInt::from_limbs(dense_limbs(limbs, rng)),
        BigInt::from_limbs(dense_limbs(half, rng))
    });

    const std::size_t eighth = std::max<std::size_t>(1, limbs / 8);
    cases.push_back(Case{
        "unbalanced_eighth",
        BigInt::from_limbs(dense_limbs(limbs, rng)),
        BigInt::from_limbs(dense_limbs(eighth, rng))
    });

    return cases;
}

} // namespace

int main() {
    std::mt19937_64 rng(0x5CA1AB1EULL);

    const std::vector<std::size_t> sizes = {
        1, 2, 4, 8, 16, 32, 64, 96, 128, 256,
        512, 1024, 2048, 4096, 8192, 16384, 32768
    };

    std::cout << "SCALAR_MULTIPLY_BENCH_V1\n";
    std::cout << "ALGORITHM\tSHAPE\tSIZE_A\tSIZE_B\tITERATIONS\t"
                 "SAMPLES\tMEDIAN_NS\tMIN_NS\tMAX_NS\n";

    std::vector<std::pair<std::size_t, double>> dense_medians;

    for (const std::size_t limbs : sizes) {
        for (const Case& current : make_cases(limbs, rng)) {
            const BigInt product = current.a * current.b;

            if (!modular_check(current.a, current.b, product)) {
                std::cerr << "FAIL: modular product check failed for "
                          << current.shape << " at " << limbs
                          << " limbs\n";
                return 1;
            }

            const int iterations = iterations_for(limbs);
            const int samples = samples_for(limbs);

            const Timings timings = time_function(
                [&current] {
                    const BigInt result = current.a * current.b;
                    asm volatile("" : : "g"(&result) : "memory");
                },
                iterations,
                samples
            );

            std::cout
                << SCALAR_BENCH_ALGORITHM << '\t'
                << current.shape << '\t'
                << current.a.limb_count() << '\t'
                << current.b.limb_count() << '\t'
                << iterations << '\t'
                << samples << '\t'
                << timings.median_ns << '\t'
                << timings.min_ns << '\t'
                << timings.max_ns << '\n';

            if (current.shape == "dense_equal")
                dense_medians.emplace_back(limbs, timings.median_ns);
        }

        std::cerr << "completed " << limbs << " limbs\n";
    }

    std::cerr << "\nDense equal-size scaling (median):\n";

    for (std::size_t i = 0; i < dense_medians.size(); ++i) {
        const auto [limbs, median] = dense_medians[i];
        std::cerr << "  " << limbs << " limbs: " << median << " ns";

        if (i > 0) {
            const double previous = dense_medians[i - 1].second;
            const double ratio = median / previous;
            const double exponent = std::log(ratio) / std::log(2.0);
            std::cerr << " | x" << ratio << " when size doubles"
                      << " (empirical exponent " << exponent << ")";
        }

        std::cerr << '\n';
    }

    return 0;
}
