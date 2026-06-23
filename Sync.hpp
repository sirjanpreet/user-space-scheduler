#ifndef SYNC_HPP
#define SYNC_HPP

#include <memory>
#include <queue>
#include "Green_Threads.hpp"
#include "Scheduler.hpp"
#include "SpinLock.hpp"

// Both primitives hand ownership straight to the next waiter on release, so a
// woken fiber already holds the lock / permit and never has to re-contend.

class GreenMutex {
public:
    void lock();
    void unlock();

private:
    SpinLock lk_;
    bool held_ = false;
    std::queue<std::unique_ptr<Green_Threads>> waiters_;
};

class GreenSemaphore {
public:
    explicit GreenSemaphore(long count) : count_(count) {}
    void acquire();
    void release();

private:
    SpinLock lk_;
    long count_;
    std::queue<std::unique_ptr<Green_Threads>> waiters_;
};

#endif // SYNC_HPP
