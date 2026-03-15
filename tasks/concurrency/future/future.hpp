#pragma once

#include <memory>
#include <variant>
#include <exception>
#include <mutex>
#include <condition_variable>

namespace stdlike {

namespace detail {

template <typename T>
struct SharedState {
  std::mutex m;
  std::condition_variable cv;

  bool ready = false;
  std::variant<T, std::exception_ptr> result;
};

}  // namespace detail

template <typename T>
class Future {
  template <typename U>
  friend class Promise;

 public:
  Future(const Future&) = delete;
  Future& operator=(const Future&) = delete;

  Future(Future&&) = default;
  Future& operator=(Future&&) = default;

  T Get() {
    if (!state_) {
      return T{};
    }

    std::unique_lock lock(state_->m);
    state_->cv.wait(lock, [&] { return state_->ready; });

    if (std::holds_alternative<std::exception_ptr>(state_->result)) {
      std::rethrow_exception(std::get<std::exception_ptr>(state_->result));
    }

    return std::get<T>(state_->result);
  }

 private:
  Future(std::shared_ptr<detail::SharedState<T>> state)
      : state_(state) {
  }

 private:
  std::shared_ptr<detail::SharedState<T>> state_;
};

}  // namespace stdlike