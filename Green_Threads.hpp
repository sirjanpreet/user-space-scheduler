#ifndef GREEN_THREADS_HPP
#define GREEN_THREADS_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <queue>
#include <functional>
#include "SpinLock.hpp"

struct Context {
    uint64_t rsp; // Stack Pointer
    uint64_t r15;
    uint64_t r14;
    uint64_t r13;
    uint64_t r12;
    uint64_t rbx;
    uint64_t rbp;
};

// Defined in assembly!
extern "C" void ctx_switch(Context* old_ctx, Context* new_ctx);

struct FiberJoin;

class Green_Threads {
public:
    Green_Threads(std::function<void()> fn, std::size_t stack_size, std::string name);
    ~Green_Threads();

    Green_Threads(const Green_Threads&) = delete;
    Green_Threads& operator=(const Green_Threads&) = delete;

    uint64_t id;
    std::string name;
    Context thread_ctx{};
    std::function<void()> func;
    std::shared_ptr<FiberJoin> join_state;

private:
    void* stack_base = nullptr;   // mmap'd region, low page is a PROT_NONE guard
    std::size_t stack_len = 0;
};

// Shared between a fiber and everyone waiting to join it. Outlives the fiber
// itself so a late joiner never touches freed memory.
struct FiberJoin {
    SpinLock lk;
    bool done = false;
    std::queue<std::unique_ptr<Green_Threads>> waiters;
};

#endif // GREEN_THREADS_HPP
