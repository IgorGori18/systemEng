#pragma once

#include "future.hpp"

#include <memory>
#include <cassert>
#include <utility>
#include <exception>
#include <variant>

namespace stdlike {

template <typename T>
class Promise {
 public:
  Promise() : state_(std::make_shared<detail::SharedState<T>>()) {}

  // Non-copyable
  Promise(const Promise&) = delete;
  Promise& operator=(const Promise&) = delete;

  // Movable
  Promise(Promise&&) = default;
  Promise& operator=(Promise&&) = default;

  // One-shot
  Future<T> MakeFuture() {
    assert(!future_made_ && "MakeFuture called more than once");
    future_made_ = true;
    return Future<T>(state_);
  }

  // One-shot
  // Fulfill promise with value
  void SetValue(T value) {
    assert(state_ && "Invalid Promise");
    std::lock_guard<std::mutex> lk(state_->m);
    assert(!state_->ready && "Value/Exception already set");
    state_->result.template emplace<0>(std::move(value));
    state_->ready = true;
    state_->cv.notify_all();
  }

  // One-shot
  // Fulfill promise with exception
  void SetException(std::exception_ptr ex) {
    assert(state_ && "Invalid Promise");
    std::lock_guard<std::mutex> lk(state_->m);
    assert(!state_->ready && "Value/Exception already set");
    state_->result.template emplace<1>(ex);
    state_->ready = true;
    state_->cv.notify_all();
  }

 private:
  std::shared_ptr<detail::SharedState<T>> state_;
  bool future_made_{false};
};

}  // namespace stdlike
