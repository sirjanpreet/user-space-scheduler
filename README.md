# C++ User-Space Thread Scheduler

A custom green thread library / scheduler built from scratch in C++. I wanted to understand how concurrency actually works under the hood, so I bypassed the OS and wrote the context switching manually, then grew it into a real **M:N work-stealing runtime** with the synchronization primitives you'd expect from one.

### Why I built this
Standard OS threads are heavy and require a system call to switch contexts. I initially tried to build a user-space scheduler using C's `setjmp`/`longjmp`, but modern Linux `glibc` encrypts the instruction pointer (pointer mangling) for security.

To get around this and actually create *new* threads, I used x86-64 assembly to manually modify the stack pointer (`%rsp`) and trick the CPU's `ret` instruction into jumping to a C++ lambda.

### What it does
* **M:N work-stealing scheduler:** Fibers are multiplexed over a pool of OS worker threads (one per core by default). Each worker owns a run-queue and steals from others when idle, so a single program scales across all hardware threads.
* **Custom context switch:** A routine in `switch.s` saves/restores the callee-saved registers and swaps the stack pointer. The initial stack frame is laid out so the first `ret` lands in the fiber's entry trampoline with ABI-correct 16-byte alignment.
* **Guard-paged stacks:** Each fiber gets an `mmap`'d stack with a `PROT_NONE` guard page underneath, so a stack overflow faults cleanly instead of silently corrupting the heap. Stack size is configurable per fiber.
* **One blocking primitive:** Everything that suspends (`yield`, `join`, channels, mutex, sleep) is built on a single `park(callback)` routine. The callback runs on the worker's stack *after* the switch and is handed ownership of the fiber, which is what makes blocking safe across OS threads.

### Features
| Primitive | API |
| --- | --- |
| Spawn + join | `Scheduler::spawn(fn[, stack, name])` → `ThreadHandle::join()` |
| Futures | `Scheduler::async(fn)` → `Future<T>::get()` |
| Mutex | `GreenMutex::lock() / unlock()` |
| Semaphore | `GreenSemaphore(n)::acquire() / release()` |
| Channel | `Channel<T>(cap)::send(v) / recv()` |
| Sleep | `Scheduler::sleep_for(duration)` |
| Identity | per-fiber id + name, `Scheduler::current_id()` |

> Blocking calls (`join`, `get`, `lock`, `recv`, `sleep_for`, `yield`) may only be used **inside** a fiber. The main thread coordinates by spawning a root fiber and calling `Scheduler::run()`.

### Usage Example
```cpp
#include "Scheduler.hpp"
#include "Channel.hpp"
#include <iostream>

int main() {
    Scheduler::spawn([] {
        auto sum = Scheduler::async([] {
            long s = 0;
            for (int i = 1; i <= 1000; ++i) s += i;
            return s;
        });
        std::cout << "sum = " << sum.get() << "\n";

        Channel<int> ch(4);
        auto p = Scheduler::spawn([&] { for (int i = 0; i < 5; ++i) ch.send(i); });
        for (int i = 0; i < 5; ++i) std::cout << "got " << ch.recv() << "\n";
        p.join();
    });

    Scheduler::run();   // runs across every hardware thread
    return 0;
}
```

### Build & Run
```sh
make
./green_threads
```
`main.cpp` exercises every primitive end to end.

### Compatibility Warning
This project manipulates CPU registers and the stack pointer directly using **x86-64 assembly**. It is written only for the **Linux System V AMD64 ABI**. May not work on other platforms.

**To run this locally:** Please use a Linux x86-64 environment.
