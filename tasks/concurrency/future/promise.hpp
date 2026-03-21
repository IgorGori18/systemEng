#pragma once

#include "future.hpp"

#include <memory>

namespace stdlike {

template <typename T>
class Promise {
 public:
  Promise()
      : state_(std::make_shared<detail::SharedState<T>>()) {
  }

  Promise(const Promise&) = delete;
  Promise& operator=(const Promise&) = delete;

  Promise(Promise&&) = default;
  Promise& operator=(Promise&&) = default;

  Future<T> MakeFuture() {
    return Future<T>(state_);
  }

  void SetValue(T value) {
    {
      std::lock_guard lock(state_->m);
      state_->result = std::move(value);
      state_->ready = true;
    }
    state_->cv.notify_one();
  }

  void SetException(std::exception_ptr ex) {
    {
      std::lock_guard lock(state_->m);
      state_->result = ex;
      state_->ready = true;
    }
    state_->cv.notify_one();
  }

 private:
  std::shared_ptr<detail::SharedState<T>> state_;
};

}  // namespace stdlike