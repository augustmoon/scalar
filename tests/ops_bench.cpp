#include "bigint.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <utility>
#include <vector>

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

        for (int i = 0; i < iterations; ++i)
            function();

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

std::vector<Limb> dense_limbs(std::size_t count, std::mt19937_64& rng) {
    std::vector<Limb> limbs(count);

    for (auto& limb : limbs)
        limb = static_cast<Limb>(rng());

    if (!limbs.empty())
        limbs.back() |= 0x80000000U;

    return limbs;
}

int iterations_for(std::size_t limbs, bool expensive) {
    if (expensive) {
        if (limbs <= 8)
            return 2000;
        if (limbs <= 64)
            return 300;
        if (limbs <= 256)
            return 30;
        if (limbs <= 1024)
            return 5;
        return 1;
    }

    if (limbs <= 8)
        return 100000;
    if (limbs <= 64)
        return 20000;
    if (limbs <= 512)
        return 2000;
    if (limbs <= 2048)
        return 300;
    return 30;
}

void report(
    const char* operation,
    std::size_t size,
    int iterations,
    int samples,
    const Timings& timings
) {
    std::cout
        << operation << '\t'
        << size << '\t'
        << iterations << '\t'
        << samples << '\t'
        << timings.median_ns << '\t'
        << timings.min_ns << '\t'
        << timings.max_ns << '\n';
}

bool check_divmod(const BigInt& a, const BigInt& b) {
    const auto [q, r] = BigInt::divmod(a, b);
    return q * b + r == a && r.abs() < b.abs();
}

bool check_isqrt(const BigInt& value, const BigInt& root) {
    const BigInt square = root * root;
    return square <= value
        && (root + BigInt(1)) * (root + BigInt(1)) > value;
}

std::uint64_t modular_pow(
    std::uint64_t base,
    std::uint64_t exponent,
    std::uint64_t modulus
) {
    std::uint64_t result = 1;
    base %= modulus;

    while (exponent != 0) {
        if ((exponent & 1) != 0)
            result = (result * base) % modulus;
        base = (base * base) % modulus;
        exponent >>= 1;
    }

    return result;
}

} // namespace

int main() {
    std::mt19937_64 rng(0x0B5E55EDULL);

    const std::vector<std::size_t> sizes = {
        1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096
    };

    std::cout << "SCALAR_OPS_BENCH_V1\n";
    std::cout << "OPERATION\tSIZE\tITERATIONS\tSAMPLES\t"
                 "MEDIAN_NS\tMIN_NS\tMAX_NS\n";

    for (const std::size_t limbs : sizes) {
        const BigInt a = BigInt::from_limbs(dense_limbs(limbs, rng));
        const BigInt b = BigInt::from_limbs(dense_limbs(limbs, rng));

        const BigInt sum = a + b;
        const BigInt difference = a - b;

        if (sum - b != a || difference + b != a) {
            std::cerr << "FAIL: addition/subtraction check at "
                      << limbs << " limbs\n";
            return 1;
        }

        const int cheap_iterations = iterations_for(limbs, false);
        const int cheap_samples = limbs <= 512 ? 7 : 5;

        report("ADD", limbs, cheap_iterations, cheap_samples,
               time_function([&a, &b] {
                   const BigInt result = a + b;
                   asm volatile("" : : "g"(&result) : "memory");
               }, cheap_iterations, cheap_samples));

        report("SUB", limbs, cheap_iterations, cheap_samples,
               time_function([&a, &b] {
                   const BigInt result = a - b;
                   asm volatile("" : : "g"(&result) : "memory");
               }, cheap_iterations, cheap_samples));

        report("CMP", limbs, cheap_iterations, cheap_samples,
               time_function([&a, &b] {
                   const int result = compare(a, b);
                   asm volatile("" : : "g"(&result) : "memory");
               }, cheap_iterations, cheap_samples));

        const BigInt divisor = BigInt::from_limbs(
            dense_limbs(std::max<std::size_t>(1, limbs / 2), rng)
        );
        const BigInt dividend = BigInt::from_limbs(
            dense_limbs(limbs, rng)
        );

        if (!check_divmod(dividend, divisor)) {
            std::cerr << "FAIL: division check at " << limbs << " limbs\n";
            return 1;
        }

        const int expensive_iterations = iterations_for(limbs, true);
        const int expensive_samples = 5;

        report("DIV", limbs, expensive_iterations, expensive_samples,
               time_function([&dividend, &divisor] {
                   const BigInt result = dividend / divisor;
                   asm volatile("" : : "g"(&result) : "memory");
               }, expensive_iterations, expensive_samples));

        report("MOD", limbs, expensive_iterations, expensive_samples,
               time_function([&dividend, &divisor] {
                   const BigInt result = dividend % divisor;
                   asm volatile("" : : "g"(&result) : "memory");
               }, expensive_iterations, expensive_samples));

        const std::string text = a.to_string();

        if (BigInt(text) != a) {
            std::cerr << "FAIL: decimal round trip at "
                      << limbs << " limbs\n";
            return 1;
        }

        const int conversion_iterations = iterations_for(limbs, true);
        const int conversion_samples = 5;

        report("PARSE", limbs, conversion_iterations, conversion_samples,
               time_function([&text] {
                   const BigInt result(text);
                   asm volatile("" : : "g"(&result) : "memory");
               }, conversion_iterations, conversion_samples));

        report("FORMAT", limbs, conversion_iterations, conversion_samples,
               time_function([&a] {
                   const std::string result = a.to_string();
                   asm volatile("" : : "g"(&result) : "memory");
               }, conversion_iterations, conversion_samples));

        const BigInt root = a.isqrt();

        if (!check_isqrt(a, root)) {
            std::cerr << "FAIL: isqrt check at " << limbs << " limbs\n";
            return 1;
        }

        report("ISQRT", limbs, conversion_iterations, conversion_samples,
               time_function([&a] {
                   const BigInt result = a.isqrt();
                   asm volatile("" : : "g"(&result) : "memory");
               }, conversion_iterations, conversion_samples));

        if (limbs <= 256) {
            constexpr std::uint64_t exponent = 17;
            const BigInt powered = b.pow(exponent);
            constexpr std::uint64_t prime = 1'000'000'007ULL;

            if (powered.mod_small(static_cast<std::uint32_t>(prime))
                != modular_pow(b.mod_small(static_cast<std::uint32_t>(prime)),
                               exponent, prime)) {
                std::cerr << "FAIL: pow modular check at "
                          << limbs << " limbs\n";
                return 1;
            }

            report("POW", limbs, conversion_iterations, conversion_samples,
                   time_function([&b] {
                       const BigInt result = b.pow(exponent);
                       asm volatile("" : : "g"(&result) : "memory");
                   }, conversion_iterations, conversion_samples));
        }

        std::cerr << "completed " << limbs << " limbs\n";
    }

    return 0;
}
