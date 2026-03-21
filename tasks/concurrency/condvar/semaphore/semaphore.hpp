#pragma once

#include <condition_variable>
#include <cstddef>

#include "../../mutex/mutex.hpp"

namespace solutions {

class Semaphore {
 public:
  explicit Semaphore(size_t initial) : count_(initial) {}

  void Acquire() {
    std::unique_lock<stdlike::Mutex> lock(mutex_);
    cv_.wait(lock, [&] { return count_ > 0; });
    --count_;
  }

  void Release() {
    {
      std::lock_guard<stdlike::Mutex> lock(mutex_);
      ++count_;
    }
    cv_.notify_one();
  }

 private:
  size_t count_;
  stdlike::Mutex mutex_;
  std::condition_variable_any cv_;
};

}  // namespace solutions