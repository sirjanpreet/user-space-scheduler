#include "Scheduler.hpp"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace {

struct Worker {
    SpinLock lk;
    std::deque<std::unique_ptr<Green_Threads>> q;
};

std::vector<Worker> g_workers;

// New fibers land here; any worker may drain or steal from it.
SpinLock g_inject_lk;
std::deque<std::unique_ptr<Green_Threads>> g_inject;

std::atomic<bool> g_running{false};
std::atomic<long> g_live{0};

std::mutex g_idle_mtx;
std::condition_variable g_idle_cv;

std::mutex g_done_mtx;
std::condition_variable g_done_cv;

struct TimerItem {
    std::chrono::steady_clock::time_point when;
    std::unique_ptr<Green_Threads> fiber;
};
struct TimerLater {
    bool operator()(const TimerItem& a, const TimerItem& b) const { return a.when > b.when; }
};
std::mutex g_timer_mtx;
std::condition_variable g_timer_cv;
std::vector<TimerItem> g_timers; // min-heap on `when`

// Per-worker state. A fiber may resume on any worker, so these are only ever
// read by whichever worker currently owns the running fiber.
thread_local Context t_sched_ctx;
thread_local Green_Threads* t_current = nullptr;
thread_local std::unique_ptr<Green_Threads> t_running;
thread_local std::function<void(std::unique_ptr<Green_Threads>)> t_park_cb;
thread_local int t_worker = -1;

void push_inject(std::unique_ptr<Green_Threads> f) {
    {
        SpinLockGuard g(g_inject_lk);
        g_inject.push_back(std::move(f));
    }
    g_idle_cv.notify_one();
}

std::unique_ptr<Green_Threads> get_work(int id) {
    {
        SpinLockGuard g(g_workers[id].lk);
        if (!g_workers[id].q.empty()) {
            auto f = std::move(g_workers[id].q.front());
            g_workers[id].q.pop_front();
            return f;
        }
    }
    {
        SpinLockGuard g(g_inject_lk);
        if (!g_inject.empty()) {
            auto f = std::move(g_inject.front());
            g_inject.pop_front();
            return f;
        }
    }
    int n = (int)g_workers.size();
    for (int i = 1; i < n; ++i) {
        int k = (id + i) % n;
        SpinLockGuard g(g_workers[k].lk);
        if (!g_workers[k].q.empty()) {
            auto f = std::move(g_workers[k].q.back()); // steal from the cold end
            g_workers[k].q.pop_back();
            return f;
        }
    }
    return nullptr;
}

void worker_loop(int id) {
    t_worker = id;
    while (g_running.load(std::memory_order_acquire)) {
        std::unique_ptr<Green_Threads> f = get_work(id);
        if (!f) {
            std::unique_lock<std::mutex> lk(g_idle_mtx);
            g_idle_cv.wait_for(lk, std::chrono::microseconds(200));
            continue;
        }
        t_current = f.get();
        t_running = std::move(f);
        ctx_switch(&t_sched_ctx, &t_current->thread_ctx);

        // Back on the worker stack: the fiber parked and left us its disposition.
        auto cb = std::move(t_park_cb);
        t_park_cb = nullptr;
        t_current = nullptr;
        cb(std::move(t_running));
    }
}

void timer_loop() {
    std::unique_lock<std::mutex> lk(g_timer_mtx);
    while (g_running.load(std::memory_order_acquire)) {
        if (g_timers.empty()) {
            g_timer_cv.wait_for(lk, std::chrono::milliseconds(2));
            continue;
        }
        auto now = std::chrono::steady_clock::now();
        if (g_timers.front().when <= now) {
            std::pop_heap(g_timers.begin(), g_timers.end(), TimerLater{});
            auto item = std::move(g_timers.back());
            g_timers.pop_back();
            lk.unlock();
            Scheduler::schedule(std::move(item.fiber));
            lk.lock();
        } else {
            g_timer_cv.wait_until(lk, g_timers.front().when);
        }
    }
}

} // namespace

void Scheduler::schedule(std::unique_ptr<Green_Threads> f) {
    if (t_worker >= 0) {
        {
            SpinLockGuard g(g_workers[t_worker].lk);
            g_workers[t_worker].q.push_back(std::move(f));
        }
        g_idle_cv.notify_one();
    } else {
        push_inject(std::move(f));
    }
}

void Scheduler::park(std::function<void(std::unique_ptr<Green_Threads>)> on_park) {
    t_park_cb = std::move(on_park);
    ctx_switch(&t_current->thread_ctx, &t_sched_ctx);
}

void Scheduler::yield() {
    park([](std::unique_ptr<Green_Threads> self) { Scheduler::schedule(std::move(self)); });
}

void Scheduler::join_state_wait(const std::shared_ptr<FiberJoin>& j) {
    park([j](std::unique_ptr<Green_Threads> self) {
        SpinLockGuard g(j->lk);
        if (j->done) Scheduler::schedule(std::move(self));
        else j->waiters.push(std::move(self));
    });
}

void ThreadHandle::join() { Scheduler::join_state_wait(j_); }

void Scheduler::sleep_for(std::chrono::nanoseconds d) {
    auto when = std::chrono::steady_clock::now() + d;
    park([when](std::unique_ptr<Green_Threads> self) {
        {
            std::lock_guard<std::mutex> g(g_timer_mtx);
            g_timers.push_back(TimerItem{when, std::move(self)});
            std::push_heap(g_timers.begin(), g_timers.end(), TimerLater{});
        }
        g_timer_cv.notify_one();
    });
}

uint64_t Scheduler::current_id() { return t_current ? t_current->id : 0; }

const std::string& Scheduler::current_name() {
    static const std::string none;
    return t_current ? t_current->name : none;
}

ThreadHandle Scheduler::spawn(std::function<void()> fn, std::size_t stack_size, std::string name) {
    auto th = std::make_unique<Green_Threads>(std::move(fn), stack_size, std::move(name));
    ThreadHandle h;
    h.j_ = th->join_state;
    h.id_ = th->id;
    h.name_ = th->name;
    g_live.fetch_add(1);
    push_inject(std::move(th));
    return h;
}

void Scheduler::thread_entry() {
    t_current->func();

    auto j = t_current->join_state;
    park([j](std::unique_ptr<Green_Threads> self) {
        {
            SpinLockGuard g(j->lk);
            j->done = true;
            while (!j->waiters.empty()) {
                Scheduler::schedule(std::move(j->waiters.front()));
                j->waiters.pop();
            }
        }
        self.reset(); // safe: we are on the worker stack, not the fiber's
        if (g_live.fetch_sub(1) == 1) {
            std::lock_guard<std::mutex> lk(g_done_mtx);
            g_done_cv.notify_all();
        }
    });
}

void Scheduler::run(unsigned num_workers) {
    if (g_live.load() == 0) return;

    unsigned n = num_workers ? num_workers : std::thread::hardware_concurrency();
    if (n == 0) n = 1;

    g_workers = std::vector<Worker>(n);
    g_running.store(true, std::memory_order_release);

    std::vector<std::thread> pool;
    pool.reserve(n);
    for (unsigned i = 0; i < n; ++i) pool.emplace_back(worker_loop, (int)i);
    std::thread timer(timer_loop);

    {
        std::unique_lock<std::mutex> lk(g_done_mtx);
        g_done_cv.wait(lk, [] { return g_live.load() == 0; });
    }

    g_running.store(false, std::memory_order_release);
    g_idle_cv.notify_all();
    g_timer_cv.notify_all();

    for (auto& t : pool) t.join();
    timer.join();

    g_workers.clear();
}
