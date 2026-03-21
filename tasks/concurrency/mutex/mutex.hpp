#pragma once

#include <atomic>
#include <cstdint>

namespace stdlike {

class Mutex {
 public:
  void Lock() {
    uint32_t expected = 0;

    if (locked_.compare_exchange_strong(expected, 1, std::memory_order_acquire)) {
      return;
    }

    for (;;) {
      waiters_.fetch_add(1, std::memory_order_relaxed);

      while (locked_.exchange(1, std::memory_order_acquire) != 0) {
        locked_.wait(1);
      }

      waiters_.fetch_sub(1, std::memory_order_relaxed);
      return;
    }
  }

  void Unlock() {
    locked_.store(0, std::memory_order_release);

    if (waiters_.load(std::memory_order_relaxed) > 0) {
      locked_.notify_one();
    }
  }
  void lock() { Lock(); }
  void unlock() { Unlock(); }
 private:
  std::atomic<uint32_t> locked_{0};
  std::atomic<uint32_t> waiters_{0};
};

}