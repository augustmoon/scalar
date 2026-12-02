# scalar

**An experiment in computing π.**

scalar is an experimental arbitrary-precision computation project built around a simple question: how far can we push the computation of π through carefully engineered arithmetic?

The project starts at the foundation: building a high-performance integer arithmetic engine from scratch, then using it to explore algorithms for computing π at increasingly large precision.

Written in modern C++, scalar is an ongoing exploration of numerical algorithms, multiplication strategies, memory management, and computational performance.

## The idea

Computing π to an enormous number of digits is not simply a matter of running a formula for longer.

At scale, the arithmetic itself becomes the problem.

Multiplication, memory allocation, intermediate values, recursion, and parallel execution all influence how efficiently a computation can progress. The algorithms chosen matter just as much as their implementation.

scalar approaches this from the ground up: rather than depending on an existing arbitrary-precision arithmetic library, it develops its own numerical foundation and optimizes it for the demands of large-scale computation.

## Mathematical foundation

The long-term goal is to implement high-precision π computation using the **Chudnovsky algorithm**, supported by binary splitting.

The intended computation pipeline is:

1. **Arbitrary-precision arithmetic** — represent and manipulate integers beyond native machine limits.
2. **Fast multiplication** — implement and optimize multiplication algorithms for increasingly large operands.
3. **Division and square roots** — expand the arithmetic engine to support the operations required by numerical computation.
4. **Binary splitting** — evaluate the Chudnovsky series efficiently.
5. **Parallel computation** — explore distributing independent subcomputations across CPU threads.
6. **Precision and verification** — validate results and measure actual computation throughput.

These are development goals, not claims of functionality already implemented.

## Arithmetic engine

The current foundation is a custom `BigInt` implementation.

It uses:

- C++20 and standard library containers.
- Little-endian 32-bit limbs.
- Base-\(2^{32}\) integer representation.
- Signed-magnitude arithmetic.
- Schoolbook multiplication for smaller operands.
- Recursive Karatsuba multiplication for larger operands.
- Compile-time configurable multiplication thresholds.

The current default Karatsuba cutoff is **96 limbs**.

The implementation is designed to be developed and optimized independently of the eventual π computation layer.

## Multiplication and performance

Multiplication is one of the central performance concerns in arbitrary-precision computation.

scalar currently uses a hybrid multiplication strategy:

**Schoolbook multiplication**

The straightforward base-case algorithm, used when operands are below the Karatsuba threshold.

**Karatsuba multiplication**

A recursive multiplication algorithm that reduces the number of submultiplications from four to three.

The implementation selects between them according to operand size.

The cutoff is configurable at compile time through `BIGINT_KARATSUBA_THRESHOLD`, allowing different configurations to be benchmarked without changing the arithmetic implementation.

Performance experiments currently examine:

- Multiplication latency across operand sizes.
- Karatsuba threshold selection.
- Allocation count and cumulative allocation traffic.
- Peak temporary memory.
- Recursive intermediate values.
- Opportunities for reusable scratch memory.

The objective is not simply to produce more digits. It is to understand and improve the computational cost of producing them.

## Correctness and verification

Performance is meaningless if the arithmetic is wrong.

scalar includes unit tests, randomized stress tests, and an independent Python verification workflow.

The test coverage includes:

- Positive and negative integer arithmetic.
- Randomized multiplication.
- Unequal operand lengths.
- Zero and internal-zero limbs.
- Maximum-value limb patterns.
- Large multiplication results.
- Algebraic identities and edge cases.
- Cross-verification against Python's arbitrary-precision integers.

Benchmark outputs are independently checked rather than trusted solely because the C++ implementation produced them.

## Architecture

The project is organized around a small C++ core:

```text
scalar/
├── include/
│   └── bigint.hpp
├── src/
│   ├── bigint.cpp
│   └── main.cpp
├── tests/
│   ├── bigint_tests.cpp
│   ├── bigint_stress.cpp
│   ├── karatsuba_bench.cpp
│   ├── alloc_profile.cpp
│   └── verify_karatsuba.py
├── CMakeLists.txt
└── README.md
```

The arithmetic implementation is separated from its executable, tests, and performance experiments.

## Technology

| Component | Technology |
|---|---|
| Language | C++20 |
| Build system | CMake |
| Compiler | GCC / compatible C++20 compiler |
| Integer representation | Custom base-\(2^{32}\) BigInt |
| Multiplication | Schoolbook + Karatsuba |
| Verification | Python arbitrary-precision integers |
| Testing | CTest |
| Optimization | Compiler optimizations and architecture-specific tuning |

There are no external arbitrary-precision arithmetic dependencies.

## Building

### Requirements

- A C++20-compatible compiler.
- CMake 3.20 or newer.
- Python 3 for independent multiplication verification.

### Compile

```bash
git clone <repository-url>
cd scalar

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
```

### Run tests

```bash
ctest --test-dir build --output-on-failure
```

### Verify multiplication

```bash
python3 tests/verify_karatsuba.py
```

### Benchmark multiplication

```bash
./build/karatsuba-bench
```

Release builds use aggressive compiler optimization and native architecture tuning where configured.

## Development roadmap

scalar is an ongoing experiment. Its development is organized around expanding the arithmetic foundation before introducing increasingly expensive numerical algorithms.

**Arithmetic**

- [x] Arbitrary-precision signed integers.
- [x] Schoolbook multiplication.
- [x] Recursive Karatsuba multiplication.
- [x] Configurable multiplication threshold.
- [x] Randomized and edge-case multiplication testing.
- [ ] Division.
- [ ] Integer square root.
- [ ] Further multiplication optimization.

**Memory and performance**

- [x] Multiplication benchmarks.
- [x] Threshold benchmarking.
- [x] Allocation profiling.
- [ ] Reusable scratch-memory workspace.
- [ ] Reduced temporary allocation overhead.
- [ ] Larger-scale performance profiling.
- [ ] Parallel multiplication experiments.

**π computation**

- [ ] Fixed-point arithmetic infrastructure.
- [ ] Chudnovsky algorithm.
- [ ] Binary splitting.
- [ ] Parallel series evaluation.
- [ ] Independent result verification.
- [ ] Large-scale digit generation.

## Design philosophy

**Build the foundation. Measure the cost. Improve the algorithm.**

scalar is intentionally being developed from the arithmetic layer upward. Each optimization should be measurable, each mathematical operation should be verifiable, and performance improvements should be demonstrated rather than assumed.

The project prioritizes correctness, reproducibility, and understanding the underlying computation over premature complexity.

## Licensing

No final license has been selected yet. Until one is explicitly added, all rights are reserved by default.

---

**π is a constant. Computing it is an engineering problem.**

scalar is an experiment in finding out how far we can take it.
