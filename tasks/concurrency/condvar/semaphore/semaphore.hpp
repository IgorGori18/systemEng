#pragma once

#include <mutex>
#include <condition_variable>
#include <cstddef>

namespace solutions {

class Semaphore {
 public:
  explicit Semaphore(size_t initial) : count_(initial) {}

  void Acquire() {
    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait(lock, [&]{ return count_ > 0; });
    --count_;
  }

  void Release() {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      ++count_;
    }
    cv_.notify_one();
  }

 private:
  size_t count_;
  std::mutex mutex_;
  std::condition_variable cv_;
};

}  // namespace solutions