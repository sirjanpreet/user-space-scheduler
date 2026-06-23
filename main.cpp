#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <vector>

#include "Channel.hpp"
#include "Scheduler.hpp"
#include "Sync.hpp"

int main() {
    // Everything that blocks (join, get, lock, recv, sleep) must run inside a
    // fiber, so a single root fiber drives the whole demo.
    Scheduler::spawn([] {
        std::cout << "[root #" << Scheduler::current_id() << "] start\n";

        // (3) named fibers + (1) join
        auto a = Scheduler::spawn([] { std::cout << "  " << Scheduler::current_name() << " ran\n"; }, 1 << 16, "alpha");
        auto b = Scheduler::spawn([] { std::cout << "  " << Scheduler::current_name() << " ran\n"; }, 1 << 16, "beta");
        a.join();
        b.join();

        // (1) futures
        auto sum = Scheduler::async([] {
            long s = 0;
            for (int i = 1; i <= 1000; ++i) s += i;
            return s;
        });
        std::cout << "  sum 1..1000 = " << sum.get() << "\n";

        // (2) mutex guarding a shared counter from many fibers in parallel
        auto counter = std::make_shared<long>(0);
        auto mtx = std::make_shared<GreenMutex>();
        std::vector<ThreadHandle> hs;
        for (int i = 0; i < 8; ++i) {
            hs.push_back(Scheduler::spawn([counter, mtx] {
                for (int k = 0; k < 1000; ++k) {
                    mtx->lock();
                    ++*counter;
                    mtx->unlock();
                }
            }));
        }
        for (auto& h : hs) h.join();
        std::cout << "  counter = " << *counter << " (expected 8000)\n";

        // (2) semaphore capping concurrency at 2 (atomics, since these fibers
        // may run on different workers at the same time)
        auto sem = std::make_shared<GreenSemaphore>(2);
        auto running = std::make_shared<std::atomic<int>>(0);
        auto peak = std::make_shared<std::atomic<int>>(0);
        std::vector<ThreadHandle> gated;
        for (int i = 0; i < 6; ++i) {
            gated.push_back(Scheduler::spawn([sem, running, peak] {
                sem->acquire();
                int now = running->fetch_add(1) + 1;
                int seen = peak->load();
                while (now > seen && !peak->compare_exchange_weak(seen, now)) {}
                Scheduler::sleep_for(std::chrono::milliseconds(5));
                running->fetch_sub(1);
                sem->release();
            }));
        }
        for (auto& h : gated) h.join();
        std::cout << "  semaphore peak concurrency = " << peak->load() << " (== 2)\n";

        // (5) channel producer / consumer
        auto ch = std::make_shared<Channel<int>>(4);
        auto prod = Scheduler::spawn([ch] {
            for (int i = 0; i < 10; ++i) ch->send(i);
        });
        auto cons = Scheduler::spawn([ch] {
            long total = 0;
            for (int i = 0; i < 10; ++i) total += ch->recv();
            std::cout << "  channel total = " << total << " (expected 45)\n";
        });
        prod.join();
        cons.join();

        // (6) sleep
        Scheduler::sleep_for(std::chrono::milliseconds(20));
        std::cout << "[root] done\n";
    });

    Scheduler::run(); // (7) M:N work-stealing across every hardware thread
    std::cout << "main: all fibers finished\n";
    return 0;
}
