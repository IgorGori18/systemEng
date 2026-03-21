#pragma once

#include "semaphore.hpp"
#include "../../mutex/mutex.hpp"

#include <deque>
#include <utility>

namespace solutions {

template <typename T>
class BlockingQueue {
 public:
  explicit BlockingQueue(size_t capacity)
      : slots_(capacity), items_(0) {}

  void Put(T value) {
    slots_.Acquire();

    {
      std::lock_guard<stdlike::Mutex> lock(mutex_);
      buffer_.push_back(std::move(value));
    }

    items_.Release();
  }

  T Take() {
    items_.Acquire();

    T value;
    {
      std::lock_guard<stdlike::Mutex> lock(mutex_);
      value = std::move(buffer_.front());
      buffer_.pop_front();
    }

    slots_.Release();
    return value;
  }

 private:
  std::deque<T> buffer_;
  stdlike::Mutex mutex_;
  Semaphore slots_;
  Semaphore items_;
};

}  // namespace solutions