cmake_minimum_required(VERSION 3.20)

project(scalar LANGUAGES CXX)

# Use C++20 for modern features and better performance
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --- Optimization Section ---
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    message(STATUS "Applying High-Performance Optimizations for i3-10100...")
    # -O3: Aggressive optimization
    # -march=native: Use AVX2/SSE instructions specific to your CPU
    # -flto: Link Time Optimization across bigint.cpp and main.cpp
    add_compile_options(-O3 -march=native -flto)
    add_link_options(-flto)
endif()
# ----------------------------

# Core library containing the BigInt logic
add_library(scalar_core
    src/bigint.cpp
)

target_include_directories(scalar_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# The main scalar executable
add_executable(scalar
    src/main.cpp
)

target_link_libraries(scalar PRIVATE scalar_core)

# Unit tests to ensure BigInt accuracy
add_executable(bigint-tests
    tests/bigint_tests.cpp
)

target_link_libraries(bigint-tests PRIVATE scalar_core)

add_executable(karatsuba-bench
    tests/karatsuba_bench.cpp
)

target_link_libraries(karatsuba-bench PRIVATE scalar_core)

add_executable(bigint-stress
    tests/bigint_stress.cpp
)

target_link_libraries(bigint-stress PRIVATE scalar_core)

add_executable(alloc-profile
    tests/alloc_profile.cpp
)

target_link_libraries(alloc-profile PRIVATE scalar_core)

# Testing setup
enable_testing()
add_test(NAME BigIntTests COMMAND bigint-tests)
add_test(NAME BigIntStress COMMAND bigint-stress)
