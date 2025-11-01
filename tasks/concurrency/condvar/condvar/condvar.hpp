// condvar.hpp
#pragma once

#include <cstdint>
#include <atomic>

namespace stdlike {

class CondVar {
 public:
  // Mutex - BasicLockable
  // https://en.cppreference.com/w/cpp/named_req/BasicLockable
  template <class Mutex>
  void Wait(Mutex& mutex) {
    uint32_t old = seq_.load(std::memory_order_acquire);


    mutex.unlock();
    seq_.wait(old, std::memory_order_acquire);
    mutex.lock();
  }

  void NotifyOne() {
    seq_.fetch_add(1, std::memory_order_acq_rel);
    seq_.notify_one();
  }

  void NotifyAll() {
    seq_.fetch_add(1, std::memory_order_acq_rel);
    seq_.notify_all();
  }

 private:
  std::atomic<uint32_t> seq_{0};
};

}  // namespace stdlike
