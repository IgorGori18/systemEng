#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>

namespace {

std::uint64_t parse_u64(const char* s, const char* name) {
    std::string value(s);
    std::size_t pos = 0;
    unsigned long long out = 0;
    try {
        out = std::stoull(value, &pos);
    } catch (...) {
        throw std::runtime_error(std::string(name) + " must be a non-negative integer");
    }
    if (pos != value.size()) {
        throw std::runtime_error(std::string(name) + " must be a non-negative integer");
    }
    return static_cast<std::uint64_t>(out);
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc != 3 && argc != 4) {
            std::cerr << "Usage: generate_data <file_path> <count> [seed]\n";
            return 1;
        }

        const std::filesystem::path file_path = argv[1];
        const std::uint64_t count = parse_u64(argv[2], "count");
        const std::uint64_t seed = (argc == 4) ? parse_u64(argv[3], "seed") : std::random_device{}();

        std::ofstream out(file_path, std::ios::binary | std::ios::trunc);
        if (!out) {
            std::cerr << "Failed to open output file: " << file_path << "\n";
            return 1;
        }

        std::mt19937_64 rng(seed);
        std::uniform_int_distribution<std::int64_t> dist(
            std::numeric_limits<std::int64_t>::min(),
            std::numeric_limits<std::int64_t>::max());

        for (std::uint64_t i = 0; i < count; ++i) {
            const std::int64_t value = dist(rng);
            out.write(reinterpret_cast<const char*>(&value), sizeof(value));
            if (!out) {
                std::cerr << "Write error at index " << i << "\n";
                return 1;
            }
        }

        std::cout << "Generated " << count << " numbers to " << file_path
                  << " with seed " << seed << "\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
