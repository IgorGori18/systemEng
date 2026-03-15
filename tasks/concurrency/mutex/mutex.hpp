#pragma once
#include <atomic>

namespace stdlike {

class Mutex {
public:
    void Lock() {
        uint32_t expected = 0;
        if (state_.compare_exchange_strong(expected, 1, std::memory_order_acquire)) {
            return;
        }
        for (;;) {
            uint32_t cur = state_.load(std::memory_order_relaxed);
            if (cur == 0) {
                uint32_t zero = 0;
                if (state_.compare_exchange_strong(zero, 1, std::memory_order_acquire)) {
                    return;
                }
                continue;
            }
            if (cur == 1) {
                if (state_.compare_exchange_strong(cur, 2, std::memory_order_acquire)) {
                }
            }
            state_.wait(2);
        }
    }

    void Unlock() {
        if (state_.fetch_sub(1, std::memory_order_release) != 1) {
            state_.store(0, std::memory_order_release);
            state_.notify_one();
        }
    }

private:
    std::atomic<uint32_t> state_{0};
};

} // namespace stdlike
