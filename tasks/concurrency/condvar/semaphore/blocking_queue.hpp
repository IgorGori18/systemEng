#pragma once

#include "tagged_semaphore.hpp"

#include <deque>
#include <utility>

namespace solutions {

// Bounded Blocking Multi-Producer/Multi-Consumer (MPMC) Queue
template <typename T>
class BlockingQueue {
 public:
  explicit BlockingQueue(size_t capacity)
      : capacity_(capacity),
        slots_(capacity_),
        items_(0),
        mutex_(1)
  {}

  // Inserts the specified element into this queue,
  // waiting if necessary for space to become available.
  void Put(T value) {
    auto slot_token = slots_.Acquire();

    {
      auto guard = mutex_.MakeGuard();
      buffer_.push_back(std::move(value));
    }

    items_.Release(std::move(slot_token));
  }

  // Retrieves and removes the head of this queue,
  // waiting if necessary until an element becomes available
  T Take() {
    auto item_token = items_.Acquire();

    T out;
    {
      auto guard = mutex_.MakeGuard();
      out = std::move(buffer_.front());
      buffer_.pop_front();
    }


    slots_.Release(std::move(item_token));

    return out;
  }

 private:
  struct Tag {};

  const size_t capacity_;
  std::deque<T> buffer_;

  TaggedSemaphore<Tag> slots_;
  TaggedSemaphore<Tag> items_;
  TaggedSemaphore<Tag> mutex_;
};

}  // namespace solutions
