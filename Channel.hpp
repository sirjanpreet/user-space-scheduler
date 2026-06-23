#ifndef CHANNEL_HPP
#define CHANNEL_HPP

#include <cstddef>
#include <deque>
#include <memory>
#include <queue>
#include "Green_Threads.hpp"
#include "Scheduler.hpp"
#include "SpinLock.hpp"

// Bounded MPMC channel. send() blocks while full, recv() blocks while empty;
// blocking is cooperative, so it parks the fiber instead of spinning a core.
template<class T>
class Channel {
public:
    explicit Channel(std::size_t capacity = 1)
        : cap_(capacity < 1 ? 1 : capacity) {}

    void send(T v) {
        lk_.lock();
        if (buf_.size() < cap_) {
            buf_.push_back(std::move(v));
            wake_one(recv_q_);
            lk_.unlock();
            return;
        }
        lk_.unlock();

        while (true) {
            bool placed = false;
            Scheduler::park([&](std::unique_ptr<Green_Threads> self) {
                SpinLockGuard g(lk_);
                if (buf_.size() < cap_) {
                    buf_.push_back(std::move(v));
                    wake_one(recv_q_);
                    placed = true;
                    Scheduler::schedule(std::move(self));
                } else {
                    send_q_.push(std::move(self));
                }
            });
            if (placed) return;
        }
    }

    T recv() {
        lk_.lock();
        if (!buf_.empty()) {
            T v = std::move(buf_.front());
            buf_.pop_front();
            wake_one(send_q_);
            lk_.unlock();
            return v;
        }
        lk_.unlock();

        T out{};
        while (true) {
            bool got = false;
            Scheduler::park([&](std::unique_ptr<Green_Threads> self) {
                SpinLockGuard g(lk_);
                if (!buf_.empty()) {
                    out = std::move(buf_.front());
                    buf_.pop_front();
                    wake_one(send_q_);
                    got = true;
                    Scheduler::schedule(std::move(self));
                } else {
                    recv_q_.push(std::move(self));
                }
            });
            if (got) return out;
        }
    }

private:
    static void wake_one(std::queue<std::unique_ptr<Green_Threads>>& q) {
        if (!q.empty()) {
            auto f = std::move(q.front());
            q.pop();
            Scheduler::schedule(std::move(f));
        }
    }

    SpinLock lk_;
    std::size_t cap_;
    std::deque<T> buf_;
    std::queue<std::unique_ptr<Green_Threads>> send_q_;
    std::queue<std::unique_ptr<Green_Threads>> recv_q_;
};

#endif // CHANNEL_HPP
