#ifndef SCHEDULER_HPP
#define SCHEDULER_HPP

#include <cstddef>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include "Green_Threads.hpp"

class ThreadHandle {
public:
    void join();
    uint64_t id() const { return id_; }
    const std::string& name() const { return name_; }

private:
    friend class Scheduler;
    template<class U> friend class Future;
    std::shared_ptr<FiberJoin> j_;
    uint64_t id_ = 0;
    std::string name_;
};

template<class T> class Future;

class Scheduler {
public:
    static constexpr std::size_t kDefaultStack = 1 << 16; // 64 KiB

    static ThreadHandle spawn(std::function<void()> fn,
                              std::size_t stack_size = kDefaultStack,
                              std::string name = "");

    template<class Fn>
    static auto async(Fn fn) -> Future<decltype(fn())>;

    static void yield();
    static void sleep_for(std::chrono::nanoseconds d);
    static void run(unsigned num_workers = 0); // 0 => one worker per hardware thread

    static uint64_t current_id();
    static const std::string& current_name();

    // Building blocks the sync primitives are written on top of.
    static void park(std::function<void(std::unique_ptr<Green_Threads>)> on_park);
    static void schedule(std::unique_ptr<Green_Threads> f);
    static void join_state_wait(const std::shared_ptr<FiberJoin>& j);

    static void thread_entry();
};

template<class T>
class Future {
public:
    T get() {
        Scheduler::join_state_wait(j_);
        return std::move(*box_);
    }

private:
    friend class Scheduler;
    std::shared_ptr<FiberJoin> j_;
    std::shared_ptr<T> box_;
};

template<class Fn>
auto Scheduler::async(Fn fn) -> Future<decltype(fn())> {
    using T = decltype(fn());
    static_assert(!std::is_void<T>::value, "async needs a non-void result; use spawn() instead");
    auto box = std::make_shared<T>();
    ThreadHandle h = spawn([fn = std::move(fn), box]() mutable { *box = fn(); });
    Future<T> fut;
    fut.j_ = h.j_;
    fut.box_ = box;
    return fut;
}

#endif // SCHEDULER_HPP
