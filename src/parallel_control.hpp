#pragma once

namespace scalar_detail {
inline thread_local bool parallel_multiply_allowed = true;

class ParallelMultiplyGuard {
public:
    explicit ParallelMultiplyGuard(bool allowed) noexcept
        : previous_(parallel_multiply_allowed) {
        parallel_multiply_allowed = allowed;
    }
    ~ParallelMultiplyGuard() { parallel_multiply_allowed = previous_; }
    ParallelMultiplyGuard(const ParallelMultiplyGuard&) = delete;
    ParallelMultiplyGuard& operator=(const ParallelMultiplyGuard&) = delete;
private:
    bool previous_;
};
}
