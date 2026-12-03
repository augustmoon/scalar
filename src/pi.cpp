#include "pi.hpp"

#include "bigint.hpp"
#include "fixed_point.hpp"
#include "parallel_control.hpp"

#include <algorithm>
#include <future>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {
struct Split { BigInt p, q, t; };

Split binary_split(std::size_t a, std::size_t b, unsigned parallel_depth = 0) {
    if (b - a == 1) {
        if (a == 0) return {BigInt(1), BigInt(1), BigInt(13'591'409)};
        const BigInt k(a);
        BigInt p = BigInt(6 * a - 5) * BigInt(2 * a - 1) * BigInt(6 * a - 1);
        BigInt q = k * k * k * BigInt(10'939'058'860'032'000LL);
        BigInt t = p * (BigInt(13'591'409) + BigInt(545'140'134) * k);
        if (a & 1U) t.negate();
        return {std::move(p), std::move(q), std::move(t)};
    }
    const std::size_t m = a + (b-a)/2;
    Split left, right;
    if (parallel_depth != 0 && b-a >= 16) {
        auto left_future = std::async(std::launch::async,
            [=] {
                scalar_detail::ParallelMultiplyGuard no_nested_multiply(false);
                return binary_split(a,m,parallel_depth-1);
            });
        right = binary_split(m,b,parallel_depth-1);
        left = left_future.get();
    } else {
        left = binary_split(a,m,parallel_depth);
        right = binary_split(m,b,parallel_depth);
    }
    return {left.p*right.p, left.q*right.q,
            left.t*right.q + left.p*right.t};
}

std::string fixed_decimal(BigInt scaled, std::size_t digits) {
    std::string s = scaled.to_string();
    if (digits == 0) return s;
    if (s.size() <= digits) s.insert(0, digits + 1 - s.size(), '0');
    const std::size_t split = s.size() - digits;
    return s.substr(0,split) + "." + s.substr(split);
}

std::string round_extra_digit(std::string value,std::size_t digits) {
    std::string packed;
    for(char c:value) if(c>='0'&&c<='9') packed.push_back(c);
    BigInt scaled(packed);
    auto [rounded,guard]=BigInt::divmod(scaled,BigInt(10));
    if(guard>=BigInt(5)) rounded.add_small(1);
    return fixed_decimal(std::move(rounded),digits);
}

BigInt scaled_pi(std::size_t fractional_digits, std::size_t guard,
                bool parallel) {
    const std::size_t work = fractional_digits + guard;
    const std::size_t terms = work / 14 + 2;
    Split s = binary_split(0, terms, parallel ? 2U : 0U);
    BigInt scale = BigInt(10).pow(static_cast<std::uint64_t>(work));
    BigInt sqrt_scaled = (BigInt(10'005) * scale * scale).isqrt();
    BigInt pi_work = BigInt(426'880) * sqrt_scaled * s.q / s.t;
    return pi_work / BigInt(10).pow(static_cast<std::uint64_t>(guard));
}
}

std::string compute_pi(std::size_t fractional_digits, bool parallel) {
    scalar_detail::ParallelMultiplyGuard no_nested_multiply(!parallel);
    constexpr std::size_t first_guard = 12;
    if (fractional_digits > std::numeric_limits<std::size_t>::max()-192)
        throw std::length_error("requested pi precision is too large");
    BigInt previous = scaled_pi(fractional_digits, first_guard, parallel);
    for (std::size_t guard = first_guard * 2; guard <= 192; guard *= 2) {
        BigInt candidate = scaled_pi(fractional_digits, guard, parallel);
        if (candidate == previous)
            return fixed_decimal(std::move(candidate), fractional_digits);
        previous = std::move(candidate);
    }
    throw std::runtime_error("pi result did not stabilize with additional guard digits");
}

std::string compute_pi_rounded(std::size_t fractional_digits,bool parallel) {
    if(fractional_digits==std::numeric_limits<std::size_t>::max())
        throw std::length_error("requested pi precision is too large");
    return round_extra_digit(compute_pi(fractional_digits+1,parallel),fractional_digits);
}

std::string compute_pi_agm(std::size_t fractional_digits) {
    constexpr std::size_t guard=32;
    if (fractional_digits > std::numeric_limits<std::size_t>::max()-guard)
        throw std::length_error("requested pi precision is too large");
    const std::size_t precision=fractional_digits+guard;
    const FixedPoint one=FixedPoint::from_integer(BigInt(1),precision);
    const FixedPoint two=FixedPoint::from_integer(BigInt(2),precision);
    const FixedPoint four=FixedPoint::from_integer(BigInt(4),precision);
    FixedPoint a=one;
    FixedPoint b=(one/two).isqrt();
    FixedPoint t=one/four;
    FixedPoint weight=one;
    bool converged=false;
    for(unsigned i=0;i<32;++i) {
        const FixedPoint old_a=a;
        a=(a+b)/two;
        b=(old_a*b).isqrt();
        const FixedPoint delta=old_a-a;
        t=t-weight*delta*delta;
        weight=weight*two;
        if((old_a.raw()-a.raw()).abs()<=BigInt(1)) { converged=true; break; }
    }
    if(!converged) throw std::runtime_error("AGM pi iteration did not converge");
    const FixedPoint pi=(a+b)*(a+b)/(four*t);
    const BigInt scaled=pi.raw()/BigInt(10).pow(static_cast<std::uint64_t>(guard));
    return fixed_decimal(scaled,fractional_digits);
}

std::string compute_pi_agm_rounded(std::size_t fractional_digits) {
    if(fractional_digits==std::numeric_limits<std::size_t>::max())
        throw std::length_error("requested pi precision is too large");
    return round_extra_digit(compute_pi_agm(fractional_digits+1),fractional_digits);
}
