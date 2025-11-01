#pragma once

// std::lock_guard, std::unique_lock
#include <mutex>
#include <condition_variable>
#include <cstdint>
#include <cstddef>

namespace solutions {

// A Counting semaphore
// Semaphores are often used to restrict the number of threads
// than can access some (physical or logical) resource
class Semaphore {
 public:
  // Creates a Semaphore with the given number of permits
  explicit Semaphore(size_t initial) : permits_(initial) {}

  // Acquires a permit from this semaphore,
  // blocking until one is available
  void Acquire() {
    std::unique_lock<std::mutex> lk(m);
    cv_.wait(lk, [this] { return permits_ > 0; });
    --permits_;
  }

  // Releases a permit, returning it to the semaphore
  void Release() {
    {
      std::lock_guard<std::mutex> lk(m);
      ++permits_;
    }
    cv_.notify_one();
  }

 private:
  // Permits
  std::mutex m;
  std::condition_variable cv_;
  size_t permits_{0};
};

}  // namespace solutions
