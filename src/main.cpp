
#include "bigint.hpp"

#include <iostream>

int main() {
    BigInt a = 123456789;
    BigInt b = 987654321;

    std::cout << "a       = " << a.to_string() << '\n';
    std::cout << "b       = " << b.to_string() << '\n';
    std::cout << "a + b   = " << (a + b).to_string() << '\n';
    std::cout << "a - b   = " << (a - b).to_string() << '\n';
    std::cout << "a * b   = " << (a * b).to_string() << '\n';

    BigInt large = 1;

    for (int i = 0; i < 100; ++i)
        large *= BigInt(10);

    std::cout << "\n10^100 = " << large.to_string() << '\n';

    return 0;
}
