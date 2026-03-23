#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: check_sorted <file_path>\n";
        return 1;
    }

    const std::filesystem::path file_path = argv[1];
    std::ifstream in(file_path, std::ios::binary);
    if (!in) {
        std::cerr << "Failed to open file: " << file_path << "\n";
        return 1;
    }

    const auto file_size = std::filesystem::file_size(file_path);
    if (file_size % sizeof(std::int64_t) != 0) {
        std::cerr << "Invalid file size: not a multiple of 8 bytes\n";
        return 1;
    }

    std::int64_t prev = 0;
    std::int64_t current = 0;
    std::uint64_t index = 0;

    if (!in.read(reinterpret_cast<char*>(&prev), sizeof(prev))) {
        std::cout << "File is empty, considered sorted\n";
        return 0;
    }
    ++index;

    while (in.read(reinterpret_cast<char*>(&current), sizeof(current))) {
        if (current < prev) {
            std::cerr << "NOT sorted at index " << index
                      << ": " << prev << " > " << current << "\n";
            return 2;
        }
        prev = current;
        ++index;
    }

    if (!in.eof()) {
        std::cerr << "Read error\n";
        return 1;
    }

    std::cout << "OK: file is sorted, numbers checked: " << index << "\n";
    return 0;
}
