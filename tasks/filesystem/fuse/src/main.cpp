#define FUSE_USE_VERSION 32

#include "mycpu/device.hpp"

#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#if __has_include(<fuse3/fuse.h>)
#include <fuse3/fuse.h>
#elif __has_include(<fuse/fuse.h>)
#include <fuse/fuse.h>
#else
#error "FUSE headers are not found"
#endif
#include <sys/stat.h>

namespace {

#ifdef __APPLE__
using fuse_attr_t = struct fuse_darwin_attr;
using fuse_fill_t = fuse_darwin_fill_dir_t;
#else
using fuse_attr_t = struct stat;
using fuse_fill_t = fuse_fill_dir_t;
#endif

struct CtrlReadBuffer {
  std::string data;
};

struct CpuFs {
  mycpu::Device device;
  std::mutex mu;

  explicit CpuFs(std::size_t units) : device(units) {
  }
};

CpuFs* State() {
  return static_cast<CpuFs*>(fuse_get_context()->private_data);
}

void SetAttr(fuse_attr_t* st, mode_t mode, nlink_t nlink, off_t size) {
#ifdef __APPLE__
  st->mode = mode;
  st->nlink = nlink;
  st->size = size;
#else
  st->st_mode = mode;
  st->st_nlink = nlink;
  st->st_size = size;
#endif
}

std::optional<std::size_t> ParseUnitPath(std::string_view path,
                                         std::string_view leaf = {}) {
  if (path.size() < 6 || path.substr(0, 5) != "/unit") {
    return std::nullopt;
  }

  const std::size_t slash = path.find('/', 5);
  std::string_view num_part =
      slash == std::string_view::npos ? path.substr(5) : path.substr(5, slash - 5);
  if (num_part.empty()) {
    return std::nullopt;
  }

  std::size_t unit = 0;
  for (char c : num_part) {
    if (c < '0' || c > '9') {
      return std::nullopt;
    }
    unit = unit * 10 + static_cast<std::size_t>(c - '0');
  }

  if (leaf.empty()) {
    if (slash != std::string_view::npos) {
      return std::nullopt;
    }
    return unit;
  }

  if (slash == std::string_view::npos) {
    return std::nullopt;
  }

  if (path.substr(slash + 1) == leaf) {
    return unit;
  }
  return std::nullopt;
}

int CpuGetAttr(const char* path, fuse_attr_t* st, struct fuse_file_info*) {
  std::memset(st, 0, sizeof(*st));
  CpuFs* fs = State();

  if (std::strcmp(path, "/") == 0) {
    SetAttr(st, S_IFDIR | 0755, 2, 0);
    return 0;
  }

  if (std::strcmp(path, "/ctrl") == 0) {
    SetAttr(st, S_IFREG | 0644, 1, 0);
    return 0;
  }

  if (auto unit = ParseUnitPath(path)) {
    if (*unit >= fs->device.UnitCount()) {
      return -ENOENT;
    }
    SetAttr(st, S_IFDIR | 0755, 2, 0);
    return 0;
  }

  if (auto unit = ParseUnitPath(path, "lram")) {
    if (*unit >= fs->device.UnitCount()) {
      return -ENOENT;
    }
    std::lock_guard<std::mutex> lock(fs->mu);
    SetAttr(st, S_IFREG | 0644, 1, static_cast<off_t>(fs->device.Lram(*unit).size()));
    return 0;
  }

  if (auto unit = ParseUnitPath(path, "pram")) {
    if (*unit >= fs->device.UnitCount()) {
      return -ENOENT;
    }
    std::lock_guard<std::mutex> lock(fs->mu);
    SetAttr(st, S_IFREG | 0644, 1, static_cast<off_t>(fs->device.Pram(*unit).size()));
    return 0;
  }

  return -ENOENT;
}

int CpuReaddir(const char* path, void* buf, fuse_fill_t filler, off_t,
               struct fuse_file_info*, enum fuse_readdir_flags) {
  CpuFs* fs = State();

  filler(buf, ".", nullptr, 0, static_cast<fuse_fill_dir_flags>(0));
  filler(buf, "..", nullptr, 0, static_cast<fuse_fill_dir_flags>(0));

  if (std::strcmp(path, "/") == 0) {
    filler(buf, "ctrl", nullptr, 0, static_cast<fuse_fill_dir_flags>(0));
    for (std::size_t i = 0; i < fs->device.UnitCount(); ++i) {
      const std::string name = "unit" + std::to_string(i);
      filler(buf, name.c_str(), nullptr, 0, static_cast<fuse_fill_dir_flags>(0));
    }
    return 0;
  }

  if (auto unit = ParseUnitPath(path)) {
    if (*unit >= fs->device.UnitCount()) {
      return -ENOENT;
    }
    filler(buf, "lram", nullptr, 0, static_cast<fuse_fill_dir_flags>(0));
    filler(buf, "pram", nullptr, 0, static_cast<fuse_fill_dir_flags>(0));
    return 0;
  }

  return -ENOENT;
}

int CpuOpen(const char* path, struct fuse_file_info* fi) {
  CpuFs* fs = State();

  if (std::strcmp(path, "/ctrl") == 0) {
    auto* snapshot = new CtrlReadBuffer();
    {
      std::lock_guard<std::mutex> lock(fs->mu);
      snapshot->data = fs->device.DrainCtrl();
    }
    fi->fh = reinterpret_cast<uint64_t>(snapshot);
    return 0;
  }

  if (auto unit = ParseUnitPath(path, "lram")) {
    return *unit < fs->device.UnitCount() ? 0 : -ENOENT;
  }

  if (auto unit = ParseUnitPath(path, "pram")) {
    return *unit < fs->device.UnitCount() ? 0 : -ENOENT;
  }

  return -ENOENT;
}

int CpuRelease(const char* path, struct fuse_file_info* fi) {
  if (std::strcmp(path, "/ctrl") == 0 && fi->fh != 0) {
    delete reinterpret_cast<CtrlReadBuffer*>(fi->fh);
    fi->fh = 0;
  }
  return 0;
}

int CpuRead(const char* path, char* buf, size_t size, off_t offset,
            struct fuse_file_info* fi) {
  CpuFs* fs = State();

  if (std::strcmp(path, "/ctrl") == 0) {
    const auto* snapshot = reinterpret_cast<const CtrlReadBuffer*>(fi->fh);
    if (snapshot == nullptr) {
      return 0;
    }
    if (static_cast<std::size_t>(offset) >= snapshot->data.size()) {
      return 0;
    }
    const std::size_t n = std::min(size, snapshot->data.size() - static_cast<std::size_t>(offset));
    std::memcpy(buf, snapshot->data.data() + offset, n);
    return static_cast<int>(n);
  }

  if (auto unit = ParseUnitPath(path, "lram")) {
    if (*unit >= fs->device.UnitCount()) {
      return -ENOENT;
    }
    std::lock_guard<std::mutex> lock(fs->mu);
    const auto& lram = fs->device.Lram(*unit);
    if (static_cast<std::size_t>(offset) >= lram.size()) {
      return 0;
    }
    const std::size_t n = std::min(size, lram.size() - static_cast<std::size_t>(offset));
    std::memcpy(buf, lram.data() + offset, n);
    return static_cast<int>(n);
  }

  if (auto unit = ParseUnitPath(path, "pram")) {
    if (*unit >= fs->device.UnitCount()) {
      return -ENOENT;
    }
    std::lock_guard<std::mutex> lock(fs->mu);
    const auto& pram = fs->device.Pram(*unit);
    if (static_cast<std::size_t>(offset) >= pram.size()) {
      return 0;
    }
    const std::size_t n = std::min(size, pram.size() - static_cast<std::size_t>(offset));
    std::memcpy(buf, pram.data() + offset, n);
    return static_cast<int>(n);
  }

  return -ENOENT;
}

int CpuWrite(const char* path, const char* data, size_t size, off_t offset,
             struct fuse_file_info*) {
  CpuFs* fs = State();

  if (std::strcmp(path, "/ctrl") == 0) {
    std::string s(data, data + size);
    std::size_t parsed = 0;
    while (parsed < s.size()) {
      while (parsed < s.size() && (s[parsed] == ' ' || s[parsed] == '\n' || s[parsed] == '\t' || s[parsed] == '\r')) {
        ++parsed;
      }
      if (parsed >= s.size()) {
        break;
      }
      std::size_t end = parsed;
      while (end < s.size() && std::isdigit(static_cast<unsigned char>(s[end]))) {
        ++end;
      }
      if (end == parsed) {
        return -EINVAL;
      }
      std::size_t id = 0;
      try {
        id = static_cast<std::size_t>(std::stoul(s.substr(parsed, end - parsed)));
      } catch (...) {
        return -EINVAL;
      }
      {
        std::lock_guard<std::mutex> lock(fs->mu);
        if (id >= fs->device.UnitCount()) {
          return -EINVAL;
        }
        fs->device.Enqueue(id);
      }
      parsed = end;
    }
    return static_cast<int>(size);
  }

  if (auto unit = ParseUnitPath(path, "lram")) {
    if (*unit >= fs->device.UnitCount() || offset < 0) {
      return -EINVAL;
    }
    std::lock_guard<std::mutex> lock(fs->mu);
    auto& lram = fs->device.Lram(*unit);
    const std::size_t off = static_cast<std::size_t>(offset);
    if (off + size > lram.size()) {
      lram.resize(off + size, 0);
    }
    std::memcpy(lram.data() + off, data, size);
    return static_cast<int>(size);
  }

  if (auto unit = ParseUnitPath(path, "pram")) {
    if (*unit >= fs->device.UnitCount() || offset < 0) {
      return -EINVAL;
    }
    std::lock_guard<std::mutex> lock(fs->mu);
    auto& pram = fs->device.Pram(*unit);
    const std::size_t off = static_cast<std::size_t>(offset);
    if (off + size > pram.size()) {
      pram.resize(off + size, '\0');
    }
    std::memcpy(pram.data() + off, data, size);
    return static_cast<int>(size);
  }

  return -ENOENT;
}

int CpuTruncate(const char* path, off_t size, struct fuse_file_info*) {
  CpuFs* fs = State();
  if (size < 0) {
    return -EINVAL;
  }

  if (auto unit = ParseUnitPath(path, "lram")) {
    if (*unit >= fs->device.UnitCount()) {
      return -ENOENT;
    }
    std::lock_guard<std::mutex> lock(fs->mu);
    fs->device.Lram(*unit).resize(static_cast<std::size_t>(size), 0);
    return 0;
  }

  if (auto unit = ParseUnitPath(path, "pram")) {
    if (*unit >= fs->device.UnitCount()) {
      return -ENOENT;
    }
    std::lock_guard<std::mutex> lock(fs->mu);
    fs->device.Pram(*unit).resize(static_cast<std::size_t>(size), '\0');
    return 0;
  }

  if (std::strcmp(path, "/ctrl") == 0) {
    return 0;
  }

  return -ENOENT;
}

}  // namespace

int main(int argc, char* argv[]) {
  std::size_t units = 4;

  std::vector<char*> fuse_argv;
  fuse_argv.push_back(argv[0]);

  for (int i = 1; i < argc; ++i) {
    const std::string_view arg = argv[i];
    constexpr std::string_view kPrefix = "--units=";
    if (arg.rfind(kPrefix, 0) == 0) {
      try {
        units = static_cast<std::size_t>(std::stoul(std::string(arg.substr(kPrefix.size()))));
      } catch (...) {
        std::fprintf(stderr, "Invalid --units value\n");
        return 2;
      }
      continue;
    }
    fuse_argv.push_back(argv[i]);
  }

  CpuFs fs(units);

  static struct fuse_operations ops {};
  ops.getattr = CpuGetAttr;
  ops.readdir = CpuReaddir;
  ops.open = CpuOpen;
  ops.release = CpuRelease;
  ops.read = CpuRead;
  ops.write = CpuWrite;
  ops.truncate = CpuTruncate;

  return fuse_main(static_cast<int>(fuse_argv.size()), fuse_argv.data(), &ops, &fs);
}
