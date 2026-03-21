#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>
#include <chrono>

namespace stdlike {

class CondVar {
 public:
  template <class Lock>
  void Wait(Lock& lock) {
    uint32_t seq = counter_.load(std::memory_order_acquire);

    lock.unlock();
    while (true) {
      counter_.wait(seq, std::memory_order_relaxed);

      uint32_t current = counter_.load(std::memory_order_acquire);
      if (current != seq) break;
    }
    lock.lock();
  }

  void NotifyOne() {
    counter_.fetch_add(1, std::memory_order_release);
    counter_.notify_one();
  }

  void NotifyAll() {
    counter_.fetch_add(1, std::memory_order_release);
    counter_.notify_all();
  }

 private:
  std::atomic<uint32_t> counter_{0};
};

}  // namespace stdlike