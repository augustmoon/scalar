#include "pi.hpp"

#include <charconv>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
void usage(std::ostream& out) {
    out << "scalar — arbitrary-precision mathematics\n\n"
        << "Usage:\n"
        << "  scalar pi [--algorithm chudnovsky|agm] [--digits N] [--round] [--output FILE] [--progress]\n"
        << "  scalar verify-pi REFERENCE [--digits N]\n"
        << "  scalar --help\n";
}

bool parse_size(std::string_view text, std::size_t& value) {
    if (text.empty()) return false;
    auto [end, error] = std::from_chars(text.data(), text.data()+text.size(), value);
    return error == std::errc{} && end == text.data()+text.size();
}

std::string read_reference(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("cannot open reference: " + path);
    return std::string(std::istreambuf_iterator<char>(input), {});
}

std::string normalize(std::string text) {
    std::string result;
    for (char c : text)
        if ((c >= '0' && c <= '9') || c == '.') result.push_back(c);
    return result;
}
}

int main(int argc, char** argv) {
    try {
        if (argc < 2 || std::string_view(argv[1]) == "--help") {
            usage(argc < 2 ? std::cout : std::cout);
            return argc < 2 ? 2 : 0;
        }
        const std::string command = argv[1];
        std::size_t digits = 100;
        std::string output_path;
        std::string reference_path;
        std::string algorithm="chudnovsky";
        bool progress = false;
        bool parallel = false;
        bool round_nearest = false;
        int i = 2;
        if (command == "verify-pi") {
            if (i >= argc) throw std::invalid_argument("verify-pi needs a reference file");
            reference_path = argv[i++];
        } else if (command != "pi") {
            usage(std::cerr);
            throw std::invalid_argument("unknown command: " + command);
        }
        while (i < argc) {
            const std::string_view option(argv[i++]);
            if (option == "--digits" && i < argc) {
                if (!parse_size(argv[i++], digits))
                    throw std::invalid_argument("digits must be a non-negative integer");
            } else if (option == "--output" && i < argc && command == "pi") {
                output_path = argv[i++];
            } else if (option == "--algorithm" && i < argc) {
                algorithm=argv[i++];
            } else if (option == "--progress" && command == "pi") {
                progress = true;
            } else if (option == "--round") {
                round_nearest = true;
            } else if (option == "--parallel") {
                parallel = true;
            } else {
                throw std::invalid_argument("invalid or incomplete option: " + std::string(option));
            }
        }

        if (algorithm!="chudnovsky" && algorithm!="agm")
            throw std::invalid_argument("algorithm must be chudnovsky or agm");
        if (parallel && algorithm!="chudnovsky")
            throw std::invalid_argument("--parallel is currently available with chudnovsky");
        if (progress) std::cerr << "Computing pi to " << digits << " fractional digits"
                                << " using " << algorithm
                                << (parallel ? " with parallel splitting...\n" : "...\n");
        const std::string result = algorithm=="agm"
            ? (round_nearest ? compute_pi_agm_rounded(digits) : compute_pi_agm(digits))
            : (round_nearest ? compute_pi_rounded(digits,parallel) : compute_pi(digits,parallel));
        if (command == "verify-pi") {
            const std::string expected = normalize(read_reference(reference_path));
            const std::string actual = normalize(result);
            if (expected.size() < actual.size() ||
                expected.compare(0, actual.size(), actual) != 0) {
                std::cerr << "Reference mismatch at requested precision.\n";
                return 1;
            }
            std::cout << "Verified " << digits << " fractional digits of pi.\n";
            return 0;
        }
        std::ostream* out = &std::cout;
        std::ofstream file;
        if (!output_path.empty()) {
            file.open(output_path, std::ios::binary);
            if (!file) throw std::runtime_error("cannot open output: " + output_path);
            out = &file;
        }
        *out << result << '\n';
        if (progress) std::cerr << "Done.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "scalar: " << e.what() << '\n';
        return 2;
    }
}
