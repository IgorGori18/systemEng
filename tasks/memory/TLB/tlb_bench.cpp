#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr std::size_t kPageSize = 4096;
volatile std::uint64_t g_sink = 0;

std::uint64_t parse_u64(const char* s, const char* name) {
    std::string str(s);
    std::size_t pos = 0;
    unsigned long long value = 0;
    try {
        value = std::stoull(str, &pos);
    } catch (...) {
        throw std::runtime_error(std::string(name) + " must be a positive integer");
    }
    if (pos != str.size() || value == 0) {
        throw std::runtime_error(std::string(name) + " must be a positive integer");
    }
    return static_cast<std::uint64_t>(value);
}

std::vector<std::uint32_t> make_seq_cycle(std::size_t pages) {
    std::vector<std::uint32_t> next(pages);
    for (std::size_t i = 0; i + 1 < pages; ++i) {
        next[i] = static_cast<std::uint32_t>(i + 1);
    }
    next.back() = 0;
    return next;
}

std::vector<std::uint32_t> make_random_cycle(std::size_t pages, std::uint64_t seed) {
    std::vector<std::uint32_t> order(pages);
    std::iota(order.begin(), order.end(), 0u);

    std::mt19937_64 rng(seed);
    std::shuffle(order.begin(), order.end(), rng);

    std::vector<std::uint32_t> next(pages);
    for (std::size_t i = 0; i + 1 < pages; ++i) {
        next[order[i]] = order[i + 1];
    }
    next[order.back()] = order.front();
    return next;
}

double bench_cycle_ns_per_access(const std::vector<std::uint32_t>& next,
                                 const std::vector<std::uint32_t>& data,
                                 std::size_t stride,
                                 std::uint64_t iters_per_page,
                                 std::uint64_t repeats) {
    const std::uint64_t pages = next.size();
    const std::uint64_t steps = pages * iters_per_page;
    const std::uint64_t warmup = std::max<std::uint64_t>(steps / 8, pages);

    std::vector<double> samples;
    samples.reserve(repeats);

    std::uint32_t page = 0;
    for (std::uint64_t r = 0; r < repeats; ++r) {
        std::uint64_t sum = 0;
        for (std::uint64_t i = 0; i < warmup; ++i) {
            page = next[page];
            sum += data[static_cast<std::size_t>(page) * stride];
        }

        const auto t0 = std::chrono::steady_clock::now();
        for (std::uint64_t i = 0; i < steps; ++i) {
            page = next[page];
            sum += data[static_cast<std::size_t>(page) * stride];
        }
        const auto t1 = std::chrono::steady_clock::now();
        g_sink ^= sum;

        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
        samples.push_back(static_cast<double>(ns) / static_cast<double>(steps));
    }

    std::sort(samples.begin(), samples.end());
    return samples[samples.size() / 2];
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        std::uint64_t min_pages = 4;
        std::uint64_t max_pages = 32768;
        std::uint64_t iters_per_page = 4096;
        std::uint64_t repeats = 7;
        std::string out_csv = "tlb_results.csv";

        if (argc >= 2) {
            min_pages = parse_u64(argv[1], "min_pages");
        }
        if (argc >= 3) {
            max_pages = parse_u64(argv[2], "max_pages");
        }
        if (argc >= 4) {
            iters_per_page = parse_u64(argv[3], "iters_per_page");
        }
        if (argc >= 5) {
            repeats = parse_u64(argv[4], "repeats");
        }
        if (argc >= 6) {
            out_csv = argv[5];
        }
        if (min_pages > max_pages) {
            throw std::runtime_error("min_pages must be <= max_pages");
        }

        std::ofstream csv(out_csv, std::ios::trunc);
        if (!csv) {
            throw std::runtime_error("Failed to open output csv file: " + out_csv);
        }
        csv << "pages,bytes,seq_ns,rand_ns\n";

        std::cout << "page_size=" << kPageSize
                  << " min_pages=" << min_pages
                  << " max_pages=" << max_pages
                  << " iters_per_page=" << iters_per_page
                  << " repeats=" << repeats << "\n";
        std::cout << std::left << std::setw(10) << "pages"
                  << std::setw(14) << "size_kb"
                  << std::setw(16) << "seq_ns/access"
                  << std::setw(16) << "rand_ns/access" << "\n";

        for (std::uint64_t pages = min_pages; pages <= max_pages; pages *= 2) {
            const std::size_t data_size = static_cast<std::size_t>(pages) * kPageSize;
            const std::size_t elems = data_size / sizeof(std::uint32_t);
            const std::size_t stride = kPageSize / sizeof(std::uint32_t);

            std::vector<std::uint32_t> data(elems);
            for (std::size_t i = 0; i < elems; ++i) {
                data[i] = static_cast<std::uint32_t>(i * 2654435761u);
            }

            const auto seq = make_seq_cycle(static_cast<std::size_t>(pages));
            const auto rnd = make_random_cycle(static_cast<std::size_t>(pages), 0xC0FFEEULL + pages);

            const double seq_ns = bench_cycle_ns_per_access(seq, data, stride, iters_per_page, repeats);
            const double rnd_ns = bench_cycle_ns_per_access(rnd, data, stride, iters_per_page, repeats);

            const double size_kb = static_cast<double>(data_size) / 1024.0;
            std::cout << std::left << std::setw(10) << pages
                      << std::setw(14) << std::fixed << std::setprecision(1) << size_kb
                      << std::setw(16) << std::setprecision(3) << seq_ns
                      << std::setw(16) << std::setprecision(3) << rnd_ns << "\n";

            csv << pages << ","
                << data_size << ","
                << std::fixed << std::setprecision(6) << seq_ns << ","
                << std::fixed << std::setprecision(6) << rnd_ns << "\n";

            if (pages > (std::numeric_limits<std::uint64_t>::max() / 2)) {
                break;
            }
        }

        std::cout << "CSV written to: " << out_csv << "\n";
        std::cout << "sink=" << g_sink << "\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
