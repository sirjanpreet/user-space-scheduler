# C++ User-Space Thread Scheduler

A custom green thread library / scheduler built from scratch in C++. I wanted to understand how concurrency actually works under the hood (like Go's goroutines), so I bypassed the OS and wrote the context switching manually.

### Why I built this
Standard OS threads (`pthreads`) are heavy and require a system call to switch contexts. I initially tried to build a user-space scheduler using C's `setjmp`/`longjmp`, but modern Linux `glibc` encrypts the instruction pointer (pointer mangling) for security. 

To get around this and actually create *new* threads, I had to drop down into x86-64 assembly to manually hijack the stack pointer (`%rsp`) and trick the CPU's `ret` instruction into jumping to a C++ lambda. 

### What it does
* **Custom Context Switch:** Wrote a routine in `switch.s` to save/restore callee-saved registers and swap the stack pointer in nanoseconds.
* **No Memory Leaks:** Thread stacks are allocated dynamically but strictly managed with `std::unique_ptr<char[]>`. 
* **Safe Clean-up:** Finished threads are pushed to a "graveyard" vector so they don't try to free their own stack while physically running on it.
* **Modern C++ API:** Uses `std::function` and `std::move` semantics so you can just pass lambdas to the scheduler.

### Usage Example
```cpp
#include "Scheduler.hpp"
#include <iostream>

int main() {
    Scheduler::spawn([] {
        std::cout << "Thread 1: Running\n";
        Scheduler::yield(); 
        std::cout << "Thread 1: Resumed\n";
    });

    Scheduler::spawn([] {
        std::cout << "Thread 2: Running\n";
        Scheduler::yield();
        std::cout << "Thread 2: Resumed\n";
    });

    Scheduler::run(); 
    return 0;
}
```

### Compatibility Warning
This project manipulates CPU registers and the stack pointer directly using **x86-64 assembly**. It is written strictly for the **Linux System V AMD64 ABI**. 

It will **not** compile or run natively on:
* ARM architecture (e.g., Apple Silicon M1/M2/M3 chips)
* Windows (different calling convention)
* macOS (different ABI / assembler directives)

**To run this locally:** Please use a Linux x86-64 environment (like WSL2 on Windows, a Docker container, or a Linux VM).