#include "bigint.hpp"

#include <cstdint>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

BigInt parse_bigint(const std::string& text) {
    return BigInt(text);
}

std::uint64_t parse_u64(const std::string& text) {
    std::size_t consumed = 0;
    const unsigned long long value = std::stoull(text, &consumed, 10);

    if (consumed != text.size())
        throw std::invalid_argument("invalid unsigned integer: " + text);

    return static_cast<std::uint64_t>(value);
}

std::uint32_t parse_u32(const std::string& text) {
    std::size_t consumed = 0;
    const unsigned long value = std::stoul(text, &consumed, 10);

    if (consumed != text.size()
        || value > 0xFFFFFFFFUL) {
        throw std::invalid_argument("invalid uint32 integer: " + text);
    }

    return static_cast<std::uint32_t>(value);
}

} // namespace

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    std::string line;

    while (std::getline(std::cin, line)) {
        if (line.empty() || line[0] == '#')
            continue;

        std::istringstream input(line);
        std::string operation;
        input >> operation;

        try {
            if (operation == "add") {
                std::string a;
                std::string b;
                input >> a >> b;
                std::cout << (parse_bigint(a) + parse_bigint(b)).to_string() << '\n';
            } else if (operation == "sub") {
                std::string a;
                std::string b;
                input >> a >> b;
                std::cout << (parse_bigint(a) - parse_bigint(b)).to_string() << '\n';
            } else if (operation == "mul") {
                std::string a;
                std::string b;
                input >> a >> b;
                std::cout << (parse_bigint(a) * parse_bigint(b)).to_string() << '\n';
            } else if (operation == "div") {
                std::string a;
                std::string b;
                input >> a >> b;
                std::cout << (parse_bigint(a) / parse_bigint(b)).to_string() << '\n';
            } else if (operation == "mod") {
                std::string a;
                std::string b;
                input >> a >> b;
                std::cout << (parse_bigint(a) % parse_bigint(b)).to_string() << '\n';
            } else if (operation == "divmod") {
                std::string a;
                std::string b;
                input >> a >> b;
                const auto [q, r] = BigInt::divmod(parse_bigint(a), parse_bigint(b));
                std::cout << q.to_string() << ' ' << r.to_string() << '\n';
            } else if (operation == "shl") {
                std::string a;
                std::string n;
                input >> a >> n;
                std::cout << (parse_bigint(a) << parse_u64(n)).to_string() << '\n';
            } else if (operation == "shr") {
                std::string a;
                std::string n;
                input >> a >> n;
                std::cout << (parse_bigint(a) >> parse_u64(n)).to_string() << '\n';
            } else if (operation == "pow") {
                std::string a;
                std::string n;
                input >> a >> n;
                std::cout << parse_bigint(a).pow(parse_u64(n)).to_string() << '\n';
            } else if (operation == "isqrt") {
                std::string a;
                input >> a;
                std::cout << parse_bigint(a).isqrt().to_string() << '\n';
            } else if (operation == "roundtrip") {
                std::string a;
                input >> a;
                std::cout << parse_bigint(a).to_string() << '\n';
            } else if (operation == "cmp") {
                std::string a;
                std::string b;
                input >> a >> b;
                std::cout << compare(parse_bigint(a), parse_bigint(b)) << '\n';
            } else if (operation == "bitlength") {
                std::string a;
                input >> a;
                std::cout << parse_bigint(a).bit_length() << '\n';
            } else if (operation == "tz") {
                std::string a;
                input >> a;
                std::cout << parse_bigint(a).trailing_zero_count() << '\n';
            } else if (operation == "bit") {
                std::string a;
                std::string n;
                input >> a >> n;
                std::cout << (parse_bigint(a).bit(parse_u64(n)) ? 1 : 0) << '\n';
            } else if (operation == "add_small") {
                std::string a;
                std::string n;
                input >> a >> n;
                BigInt value = parse_bigint(a);
                value.add_small(parse_u32(n));
                std::cout << value.to_string() << '\n';
            } else if (operation == "sub_small") {
                std::string a;
                std::string n;
                input >> a >> n;
                BigInt value = parse_bigint(a);
                value.subtract_small(parse_u32(n));
                std::cout << value.to_string() << '\n';
            } else if (operation == "mul_small") {
                std::string a;
                std::string n;
                input >> a >> n;
                BigInt value = parse_bigint(a);
                value.multiply_small(parse_u32(n));
                std::cout << value.to_string() << '\n';
            } else if (operation == "div_small") {
                std::string a;
                std::string n;
                input >> a >> n;
                BigInt value = parse_bigint(a);
                const std::uint32_t remainder = value.divide_small(parse_u32(n));
                std::cout << value.to_string() << ' ' << remainder << '\n';
            } else if (operation == "mod_small") {
                std::string a;
                std::string n;
                input >> a >> n;
                std::cout << parse_bigint(a).mod_small(parse_u32(n)) << '\n';
            } else if (operation == "int64") {
                std::string a;
                input >> a;
                std::cout << parse_bigint(a).to_int64() << '\n';
            } else if (operation == "uint64") {
                std::string a;
                input >> a;
                std::cout << parse_bigint(a).to_uint64() << '\n';
            } else {
                throw std::invalid_argument("unknown operation: " + operation);
            }
        } catch (const std::exception& error) {
            std::cerr << "oracle error: " << error.what()
                      << " (input: " << line << ")\n";
            return 1;
        }
    }

    return 0;
}
