#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <Windows.h>
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {

constexpr std::uint64_t kInt64Size = sizeof(std::int64_t);

std::uint64_t align_down(std::uint64_t value, std::uint64_t alignment) {
    if (alignment == 0) {
        return value;
    }
    return value - (value % alignment);
}

std::uint64_t parse_limit_mb(const char* arg) {
    std::string s(arg);
    std::size_t pos = 0;
    unsigned long long mb = 0;
    try {
        mb = std::stoull(s, &pos);
    } catch (...) {
        throw std::runtime_error("Memory limit must be a positive integer (MB)");
    }
    if (pos != s.size() || mb == 0) {
        throw std::runtime_error("Memory limit must be a positive integer (MB)");
    }
    return static_cast<std::uint64_t>(mb) * 1024ULL * 1024ULL;
}

std::uint64_t compute_payload_window(std::uint64_t memory_limit,
                                     std::uint64_t concurrent_windows) {
    if (concurrent_windows == 0) {
        throw std::runtime_error("Internal error: concurrent_windows is zero");
    }
    if (memory_limit == 0) {
        throw std::runtime_error("Memory limit must be positive");
    }

    const std::uint64_t per_window_budget = memory_limit / concurrent_windows;
    const std::uint64_t payload = align_down(per_window_budget,
                                             kInt64Size);
    if (payload == 0) {
        throw std::runtime_error("Memory limit is too small to map at least one int64");
    }
    return payload;
}

#ifdef _WIN32
class File {
public:
    File(const std::filesystem::path& path, bool create)
        : path_(path), handle_(INVALID_HANDLE_VALUE), mapping_(nullptr) {
        const DWORD disposition = create ? OPEN_ALWAYS : OPEN_EXISTING;
        handle_ = CreateFileA(path.string().c_str(), GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ, nullptr, disposition,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle_ == INVALID_HANDLE_VALUE) {
            throw std::runtime_error("Failed to open file: " + path.string());
        }
        refresh_mapping();
    }

    ~File() {
        if (mapping_) {
            CloseHandle(mapping_);
        }
        if (handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
        }
    }

    std::uint64_t size() const {
        LARGE_INTEGER li{};
        if (!GetFileSizeEx(handle_, &li)) {
            throw std::runtime_error("GetFileSizeEx failed for: " + path_.string());
        }
        return static_cast<std::uint64_t>(li.QuadPart);
    }

    void resize(std::uint64_t new_size) {
        LARGE_INTEGER li{};
        li.QuadPart = static_cast<LONGLONG>(new_size);
        if (!SetFilePointerEx(handle_, li, nullptr, FILE_BEGIN) || !SetEndOfFile(handle_)) {
            throw std::runtime_error("Failed to resize file: " + path_.string());
        }
        refresh_mapping();
    }

    HANDLE mapping() const {
        return mapping_;
    }

    std::uint64_t granularity() const {
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        return static_cast<std::uint64_t>(si.dwAllocationGranularity);
    }

private:
    void refresh_mapping() {
        if (mapping_) {
            CloseHandle(mapping_);
            mapping_ = nullptr;
        }
        mapping_ = CreateFileMappingA(handle_, nullptr, PAGE_READWRITE,
                                      0, 0, nullptr);
        if (!mapping_) {
            throw std::runtime_error("CreateFileMapping failed for: " + path_.string());
        }
    }

    std::filesystem::path path_;
    HANDLE handle_;
    HANDLE mapping_;
};

class MappedWindow {
public:
    MappedWindow(File& file, std::uint64_t offset, std::uint64_t length)
        : base_(nullptr), data_(nullptr), length_(length), mapped_length_(0) {
        if (length == 0) {
            return;
        }

        const std::uint64_t gran = file.granularity();
        const std::uint64_t aligned = align_down(offset, gran);
        const std::uint64_t delta = offset - aligned;
        mapped_length_ = length + delta;

        const DWORD off_hi = static_cast<DWORD>((aligned >> 32) & 0xFFFFFFFFULL);
        const DWORD off_lo = static_cast<DWORD>(aligned & 0xFFFFFFFFULL);

        base_ = MapViewOfFile(file.mapping(), FILE_MAP_ALL_ACCESS, off_hi, off_lo,
                              static_cast<SIZE_T>(mapped_length_));
        if (!base_) {
            throw std::runtime_error("MapViewOfFile failed");
        }
        data_ = static_cast<char*>(base_) + delta;
    }

    ~MappedWindow() {
        if (base_) {
            FlushViewOfFile(base_, static_cast<SIZE_T>(mapped_length_));
            UnmapViewOfFile(base_);
        }
    }

    void* data() const {
        return data_;
    }

    std::uint64_t length() const {
        return length_;
    }

private:
    void* base_;
    void* data_;
    std::uint64_t length_;
    std::uint64_t mapped_length_;
};

#else
class File {
public:
    File(const std::filesystem::path& path, bool create)
        : path_(path), fd_(-1) {
        const int flags = create ? (O_RDWR | O_CREAT) : O_RDWR;
        fd_ = open(path.c_str(), flags, 0644);
        if (fd_ < 0) {
            throw std::runtime_error("Failed to open file: " + path.string());
        }
    }

    ~File() {
        if (fd_ >= 0) {
            close(fd_);
        }
    }

    std::uint64_t size() const {
        struct stat st{};
        if (fstat(fd_, &st) != 0) {
            throw std::runtime_error("fstat failed for: " + path_.string());
        }
        return static_cast<std::uint64_t>(st.st_size);
    }

    void resize(std::uint64_t new_size) {
        if (ftruncate(fd_, static_cast<off_t>(new_size)) != 0) {
            throw std::runtime_error("Failed to resize file: " + path_.string());
        }
    }

    int fd() const {
        return fd_;
    }

    std::uint64_t granularity() const {
        long p = sysconf(_SC_PAGE_SIZE);
        if (p <= 0) {
            throw std::runtime_error("sysconf(_SC_PAGE_SIZE) failed");
        }
        return static_cast<std::uint64_t>(p);
    }

private:
    std::filesystem::path path_;
    int fd_;
};

class MappedWindow {
public:
    MappedWindow(File& file, std::uint64_t offset, std::uint64_t length)
        : base_(nullptr), data_(nullptr), length_(length), mapped_length_(0) {
        if (length == 0) {
            return;
        }

        const std::uint64_t gran = file.granularity();
        const std::uint64_t aligned = align_down(offset, gran);
        const std::uint64_t delta = offset - aligned;
        mapped_length_ = length + delta;

        base_ = mmap(nullptr, mapped_length_, PROT_READ | PROT_WRITE,
                     MAP_SHARED, file.fd(), static_cast<off_t>(aligned));
        if (base_ == MAP_FAILED) {
            throw std::runtime_error("mmap failed");
        }
        data_ = static_cast<char*>(base_) + delta;
    }

    ~MappedWindow() {
        if (base_ && base_ != MAP_FAILED) {
            msync(base_, mapped_length_, MS_SYNC);
            munmap(base_, mapped_length_);
        }
    }

    void* data() const {
        return data_;
    }

    std::uint64_t length() const {
        return length_;
    }

private:
    void* base_;
    void* data_;
    std::uint64_t length_;
    std::uint64_t mapped_length_;
};
#endif

struct Reader {
    File* file = nullptr;
    std::uint64_t current = 0;
    std::uint64_t end = 0;
    std::uint64_t window_bytes = 0;

    std::unique_ptr<MappedWindow> map;
    const std::int64_t* ptr = nullptr;
    std::uint64_t count = 0;
    std::uint64_t idx = 0;

    explicit Reader(File& f, std::uint64_t begin, std::uint64_t finish, std::uint64_t w)
        : file(&f), current(begin), end(finish), window_bytes(w) {
        refill();
    }

    bool empty() const {
        return current >= end && idx >= count;
    }

    std::int64_t value() const {
        return ptr[idx];
    }

    void pop() {
        ++idx;
        if (idx >= count) {
            refill();
        }
    }

private:
    void refill() {
        map.reset();
        ptr = nullptr;
        count = 0;
        idx = 0;

        if (current >= end) {
            return;
        }
        const std::uint64_t bytes = std::min(window_bytes, end - current);
        map = std::make_unique<MappedWindow>(*file, current, bytes);
        ptr = static_cast<const std::int64_t*>(map->data());
        count = bytes / kInt64Size;
        current += bytes;
    }
};

struct Writer {
    File* file = nullptr;
    std::uint64_t current = 0;
    std::uint64_t end = 0;
    std::uint64_t window_bytes = 0;

    std::unique_ptr<MappedWindow> map;
    std::int64_t* ptr = nullptr;
    std::uint64_t count = 0;
    std::uint64_t idx = 0;

    explicit Writer(File& f, std::uint64_t begin, std::uint64_t finish, std::uint64_t w)
        : file(&f), current(begin), end(finish), window_bytes(w) {
        refill();
    }

    void push(std::int64_t value) {
        ptr[idx++] = value;
        if (idx >= count) {
            refill();
        }
    }

private:
    void refill() {
        map.reset();
        ptr = nullptr;
        count = 0;
        idx = 0;

        if (current >= end) {
            return;
        }
        const std::uint64_t bytes = std::min(window_bytes, end - current);
        map = std::make_unique<MappedWindow>(*file, current, bytes);
        ptr = static_cast<std::int64_t*>(map->data());
        count = bytes / kInt64Size;
        current += bytes;
    }
};

void copy_region(File& src, File& dst, std::uint64_t begin, std::uint64_t end,
                 std::uint64_t memory_limit) {
    if (begin >= end) {
        return;
    }
    const std::uint64_t window = compute_payload_window(memory_limit, 2);

    std::uint64_t offset = begin;
    while (offset < end) {
        const std::uint64_t bytes = std::min(window, end - offset);
        MappedWindow src_map(src, offset, bytes);
        MappedWindow dst_map(dst, offset, bytes);
        std::memcpy(dst_map.data(), src_map.data(), static_cast<std::size_t>(bytes));
        offset += bytes;
    }
}

void merge_runs(File& src, File& dst,
                std::uint64_t left_begin, std::uint64_t left_end,
                std::uint64_t right_begin, std::uint64_t right_end,
                std::uint64_t memory_limit) {
    const std::uint64_t window = compute_payload_window(memory_limit, 3);

    Reader left(src, left_begin, left_end, window);
    Reader right(src, right_begin, right_end, window);
    Writer out(dst, left_begin, right_end, window);

    while (!left.empty() && !right.empty()) {
        if (left.value() <= right.value()) {
            out.push(left.value());
            left.pop();
        } else {
            out.push(right.value());
            right.pop();
        }
    }
    while (!left.empty()) {
        out.push(left.value());
        left.pop();
    }
    while (!right.empty()) {
        out.push(right.value());
        right.pop();
    }
}

void sort_chunks(File& file, std::uint64_t file_size, std::uint64_t chunk_bytes) {
    for (std::uint64_t offset = 0; offset < file_size; offset += chunk_bytes) {
        const std::uint64_t bytes = std::min(chunk_bytes, file_size - offset);
        MappedWindow map(file, offset, bytes);
        auto* begin = static_cast<std::int64_t*>(map.data());
        const std::uint64_t n = bytes / kInt64Size;
        std::sort(begin, begin + static_cast<std::ptrdiff_t>(n));
    }
}

void external_sort(const std::filesystem::path& file_path, std::uint64_t memory_limit) {
    File input(file_path, false);
    const std::uint64_t file_size = input.size();

    if (file_size == 0) {
        return;
    }
    if (file_size % kInt64Size != 0) {
        throw std::runtime_error("File size must be a multiple of 8 bytes");
    }
    if (memory_limit < kInt64Size) {
        throw std::runtime_error("Memory limit is too small, minimum is 8 bytes");
    }

    const std::uint64_t chunk_bytes = compute_payload_window(memory_limit, 1);

    sort_chunks(input, file_size, chunk_bytes);

    if (chunk_bytes >= file_size) {
        return;
    }

    const std::filesystem::path tmp_path = file_path.string() + ".tmp_sort";
    File temp(tmp_path, true);
    temp.resize(file_size);

    bool source_is_input = true;
    std::uint64_t run_bytes = chunk_bytes;

    while (run_bytes < file_size) {
        File& src = source_is_input ? input : temp;
        File& dst = source_is_input ? temp : input;

        for (std::uint64_t start = 0; start < file_size; start += 2 * run_bytes) {
            const std::uint64_t left_begin = start;
            const std::uint64_t left_end = std::min(start + run_bytes, file_size);
            const std::uint64_t right_begin = left_end;
            const std::uint64_t right_end = std::min(start + 2 * run_bytes, file_size);

            if (right_begin >= right_end) {
                copy_region(src, dst, left_begin, left_end, memory_limit);
            } else {
                merge_runs(src, dst, left_begin, left_end, right_begin, right_end,
                           memory_limit);
            }
        }

        run_bytes *= 2;
        source_is_input = !source_is_input;
    }

    if (!source_is_input) {
        copy_region(temp, input, 0, file_size, memory_limit);
    }

    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc != 2 && argc != 3) {
            std::cerr << "Usage: sort_data <file_path> [memory_limit_mb]\n";
            return 1;
        }

        const std::filesystem::path file_path = argv[1];
        if (!std::filesystem::exists(file_path)) {
            std::cerr << "File does not exist: " << file_path << "\n";
            return 1;
        }

        std::uint64_t limit_bytes = 0;
        if (argc == 3) {
            limit_bytes = parse_limit_mb(argv[2]);
        } else {
            const std::uint64_t file_size = std::filesystem::file_size(file_path);
            limit_bytes = std::max<std::uint64_t>(kInt64Size, file_size / 10);
        }

        external_sort(file_path, limit_bytes);
        std::cout << "Sorting completed successfully\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
