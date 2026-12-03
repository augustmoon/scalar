#include "bigint.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <random>
#include <vector>

namespace {

struct AllocationStats {
    std::uint64_t count = 0;
    std::uint64_t bytes = 0;
    std::uint64_t current = 0;
    std::uint64_t peak = 0;
};

AllocationStats* active = nullptr;

struct Header {
    std::size_t size;
    std::size_t pad;
};

static_assert(sizeof(Header) % alignof(std::max_align_t) == 0);

void* allocate(std::size_t size) {
    if (size > static_cast<std::size_t>(-1) - sizeof(Header))
        throw std::bad_alloc();

    void* memory = std::malloc(sizeof(Header) + size);
    if (memory == nullptr)
        throw std::bad_alloc();

    auto* header = static_cast<Header*>(memory);
    header->size = size;

    if (active != nullptr) {
        active->count += 1;
        active->bytes += size;
        active->current += size;

        if (active->current > active->peak)
            active->peak = active->current;
    }

    return header + 1;
}

void release(void* pointer) noexcept {
    if (pointer == nullptr)
        return;

    auto* header = static_cast<Header*>(pointer) - 1;

    if (active != nullptr)
        active->current -= header->size;

    std::free(header);
}

BigInt random_bigint(std::size_t limb_count, std::mt19937_64& rng) {
    std::vector<BigInt::Limb> limbs(limb_count);

    for (auto& limb : limbs)
        limb = static_cast<BigInt::Limb>(rng());

    limbs.back() |= 0x80000000U;
    return BigInt::from_limbs(std::move(limbs));
}

int iterations_for(std::size_t limbs) {
    if (limbs <= 8)
        return 2000;
    if (limbs <= 128)
        return 200;
    if (limbs <= 1024)
        return 20;
    if (limbs <= 4096)
        return 5;
    return 2;
}

double median_ns(
    const BigInt& a,
    const BigInt& b,
    int iterations,
    int samples
) {
    std::vector<double> timings;
    timings.reserve(static_cast<std::size_t>(samples));

    for (int sample = 0; sample < samples; ++sample) {
        const auto start = std::chrono::steady_clock::now();

        for (int i = 0; i < iterations; ++i) {
            const BigInt result = a * b;
            asm volatile("" : : "g"(&result) : "memory");
        }

        const auto stop = std::chrono::steady_clock::now();
        const double elapsed = static_cast<double>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                stop - start
            ).count()
        );

        timings.push_back(elapsed / iterations);
    }

    std::sort(timings.begin(), timings.end());
    return timings[timings.size() / 2];
}

} // namespace

void* operator new(std::size_t size) {
    return allocate(size);
}

void* operator new[](std::size_t size) {
    return allocate(size);
}

void operator delete(void* pointer) noexcept {
    release(pointer);
}

void operator delete[](void* pointer) noexcept {
    release(pointer);
}

void operator delete(void* pointer, std::size_t) noexcept {
    release(pointer);
}

void operator delete[](void* pointer, std::size_t) noexcept {
    release(pointer);
}

int main() {
    std::mt19937_64 rng(0xB16B00B5ULL);

    const std::vector<std::size_t> sizes = {
        1, 2, 4, 8, 16, 32, 64, 96, 128, 256,
        512, 1024, 2048, 4096, 8192
    };

    std::cout << "SCALAR_ALLOC_PROFILE_V1\n";
    std::cout << "SIZE\tALLOCS\tBYTES\tPEAK_BYTES\tTOP_LEVEL_CALLS\t"
                 "RECURSIVE_CALLS\tMAX_DEPTH\tSCHOOLBOOK_CALLS\t"
                 "KARATSUBA_CALLS\tCHUNKED_CALLS\tTOOM_CALLS\t"
                 "NTT_CALLS\tMEDIAN_NS\n";

    for (const std::size_t size : sizes) {
        const BigInt a = random_bigint(size, rng);
        const BigInt b = random_bigint(size, rng);

        {
            const BigInt warmup = a * b;
            asm volatile("" : : "g"(&warmup) : "memory");
        }

        AllocationStats stats;
        bigint_reset_mul_stats();

        active = &stats;
        BigInt result = a * b;
        active = nullptr;

        asm volatile("" : : "g"(&result) : "memory");
        const BigIntMulStats mul_stats = bigint_mul_stats();

        const int iterations = iterations_for(size);
        const double runtime = median_ns(a, b, iterations, 5);

        std::cout
            << size << '\t'
            << stats.count << '\t'
            << stats.bytes << '\t'
            << stats.peak << '\t'
            << mul_stats.top_level_calls << '\t'
            << mul_stats.recursive_calls << '\t'
            << mul_stats.max_depth << '\t'
            << mul_stats.schoolbook_calls << '\t'
            << mul_stats.karatsuba_calls << '\t'
            << mul_stats.chunked_calls << '\t'
            << mul_stats.toom_calls << '\t'
            << mul_stats.ntt_calls << '\t'
            << runtime << '\n';
    }

    return 0;
}
