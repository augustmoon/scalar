#include "bigint.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <random>
#include <vector>

namespace {

struct Stats {
    std::uint64_t count = 0;
    std::uint64_t bytes = 0;
    std::uint64_t current = 0;
    std::uint64_t peak = 0;
};

Stats* active = nullptr;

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
        32, 64, 96, 128, 256, 512, 1024, 2048, 4096, 8192, 16384
    };

    std::cout << "ALLOC_PROFILE_V1\n";
    std::cout << "SIZE\tALLOCS\tBYTES\tPEAK_BYTES\n";

    for (const std::size_t size : sizes) {
        const BigInt a = random_bigint(size, rng);
        const BigInt b = random_bigint(size, rng);

        BigInt warmup = a * b;
        asm volatile("" : : "g"(&warmup) : "memory");

        Stats stats;
        active = &stats;
        BigInt result = a * b;
        active = nullptr;
        asm volatile("" : : "g"(&result) : "memory");

        std::cout
            << size << '\t'
            << stats.count << '\t'
            << stats.bytes << '\t'
            << stats.peak << '\n';
    }
}
