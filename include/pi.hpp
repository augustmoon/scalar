#pragma once

#include <cstddef>
#include <string>

/** Compute pi rounded down to the requested number of fractional digits. */
std::string compute_pi(std::size_t fractional_digits, bool parallel = false);
std::string compute_pi_rounded(std::size_t fractional_digits, bool parallel = false);

/** Independent Gauss-Legendre/AGM pi computation for comparison. */
std::string compute_pi_agm(std::size_t fractional_digits);
std::string compute_pi_agm_rounded(std::size_t fractional_digits);
