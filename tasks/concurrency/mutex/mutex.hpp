#pragma once

#include <atomic>
#include <cstdint>

namespace stdlike {

class Mutex {
 public:
  void Lock() {
    uint32_t expected = 0;
    if (state_.compare_exchange_strong(
            expected, 1, std::memory_order_acquire, std::memory_order_relaxed)) {
      return;
    }

    while (true) {
      const uint32_t prev = state_.exchange(2, std::memory_order_acquire);
      if (prev == 0) {
        return;
      }
      state_.wait(2, std::memory_order_relaxed);
    }
  }

  void Unlock() {
    if (state_.fetch_sub(1, std::memory_order_release) == 1) {
      return;
    }
    state_.store(0, std::memory_order_release);
    state_.notify_one();
  }

  bool TryLock() {
    uint32_t expected = 0;
    return state_.compare_exchange_strong(
        expected, 1, std::memory_order_acquire, std::memory_order_relaxed);
  }

  void lock() {
    Lock();
  }

  void unlock() {
    Unlock();
  }

  bool try_lock() {
    return TryLock();
  }

 private:
  std::atomic<uint32_t> state_{0};
};

}  // namespace stdlike
