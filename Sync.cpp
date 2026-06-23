#include "Sync.hpp"

void GreenMutex::lock() {
    lk_.lock();
    if (!held_) {
        held_ = true;
        lk_.unlock();
        return;
    }
    lk_.unlock();

    Scheduler::park([this](std::unique_ptr<Green_Threads> self) {
        SpinLockGuard g(lk_);
        if (!held_) {
            held_ = true;
            Scheduler::schedule(std::move(self));
        } else {
            waiters_.push(std::move(self));
        }
    });
}

void GreenMutex::unlock() {
    SpinLockGuard g(lk_);
    if (waiters_.empty()) {
        held_ = false;
    } else {
        auto w = std::move(waiters_.front());
        waiters_.pop();
        Scheduler::schedule(std::move(w)); // stays held: ownership passes to w
    }
}

void GreenSemaphore::acquire() {
    lk_.lock();
    if (count_ > 0) {
        --count_;
        lk_.unlock();
        return;
    }
    lk_.unlock();

    Scheduler::park([this](std::unique_ptr<Green_Threads> self) {
        SpinLockGuard g(lk_);
        if (count_ > 0) {
            --count_;
            Scheduler::schedule(std::move(self));
        } else {
            waiters_.push(std::move(self));
        }
    });
}

void GreenSemaphore::release() {
    SpinLockGuard g(lk_);
    if (waiters_.empty()) {
        ++count_;
    } else {
        auto w = std::move(waiters_.front());
        waiters_.pop();
        Scheduler::schedule(std::move(w)); // pass the permit straight over
    }
}
