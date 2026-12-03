#pragma once

#include "bigint.hpp"

#include <vector>

namespace scalar_detail {
std::vector<BigInt::Limb> multiply_ntt(const std::vector<BigInt::Limb>& a,
                                      const std::vector<BigInt::Limb>& b);
}
