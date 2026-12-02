#include "bigint.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <utility>
#include <vector>

using Clock = std::chrono::steady_clock;

BigInt random_bigint(std::size_t limb_count, std::mt19937_64& rng) {
    std::vector<BigInt::Limb> limbs(limb_count);

    for (auto& limb : limbs) {
        limb = static_cast<BigInt::Limb>(rng());
    }

    limbs.back() |= 0x80000000U;
    return BigInt::from_limbs(std::move(limbs));
}

double median(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

int main() {
    std::mt19937_64 rng(0xB16B00B5ULL);

    const std::vector<std::size_t> sizes = {
        32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384
    };

    std::cout << "KARATSUBA_BENCH_V1\n";

    for (const std::size_t size : sizes) {
        BigInt a = random_bigint(size, rng);
        BigInt b = random_bigint(size, rng);

        const int iterations =
            size <= 32    ? 2000 :
            size <= 64    ? 1000 :
            size <= 128   ? 500  :
            size <= 256   ? 200  :
            size <= 512   ? 100  :
            size <= 1024  ? 50   :
            size <= 2048  ? 25   :
            size <= 4096  ? 10   :
            size <= 8192  ? 5    : 3;

        constexpr int sample_count = 7;

        BigInt result = a * b; // warm-up
        std::vector<double> timings;
        timings.reserve(sample_count);

        for (int sample = 0; sample < sample_count; ++sample) {
            const auto start = Clock::now();

            for (int i = 0; i < iterations; ++i) {
                result = a * b;

                // Prevent the compiler from discarding the result.
                asm volatile("" : : "g"(&result) : "memory");
            }

            const auto stop = Clock::now();

            const auto elapsed =
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                    stop - start
                ).count();

            timings.push_back(
                static_cast<double>(elapsed) / iterations
            );
        }

        const double median_ns = median(timings);

        std::cout
            << "CASE\t" << size
            << '\t' << a.to_string()
            << '\t' << b.to_string()
            << '\t' << result.to_string()
            << '\t' << median_ns
            << '\n';

        std::cerr << "completed " << size
                  << " limbs; median "
                  << median_ns << " ns\n";
    }
}
