#pragma once

#include <memory>
#include <cassert>
#include <mutex>
#include <condition_variable>
#include <variant>
#include <exception>
#include <utility>

namespace stdlike {

namespace detail {

template <typename T>
struct SharedState {
  std::mutex m;
  std::condition_variable cv;
  bool ready{false};
  bool got{false};
  std::variant<T, std::exception_ptr> result;
};

}  // namespace detail

template <typename T>
class Promise; // вперед

template <typename T>
class Future {
  template <typename U>
  friend class Promise;

 public:
  // Non-copyable
  Future(const Future&) = delete;
  Future& operator=(const Future&) = delete;

  // Movable
  Future(Future&&) = default;
  Future& operator=(Future&&) = default;

  // One-shot
  // Wait for result (value or exception)
  T Get() {
    assert(state_ && "Invalid Future");
    std::unique_lock<std::mutex> lk(state_->m);
    state_->cv.wait(lk, [&]{ return state_->ready; });

    assert(!state_->got && "Future::Get called more than once");
    state_->got = true;

    if (std::holds_alternative<std::exception_ptr>(state_->result)) {
      std::exception_ptr ex = std::get<std::exception_ptr>(state_->result);
      lk.unlock();
      std::rethrow_exception(ex);
    }
    T value = std::move(std::get<T>(state_->result));
    return value;
  }

 private:
  Future() = default;
  explicit Future(std::shared_ptr<detail::SharedState<T>> st) : state_(std::move(st)) {}

 private:
  std::shared_ptr<detail::SharedState<T>> state_;
};

}  // namespace stdlike
