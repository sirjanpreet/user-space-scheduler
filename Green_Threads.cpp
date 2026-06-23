#include "Green_Threads.hpp"
#include "Scheduler.hpp"

#include <atomic>
#include <new>
#include <sys/mman.h>
#include <unistd.h>

namespace {
std::atomic<uint64_t> g_next_id{1};
}

Green_Threads::Green_Threads(std::function<void()> fn, std::size_t stack_size, std::string nm)
    : id(g_next_id.fetch_add(1)),
      name(std::move(nm)),
      func(std::move(fn)),
      join_state(std::make_shared<FiberJoin>()) {

    std::size_t page = (std::size_t)sysconf(_SC_PAGESIZE);
    std::size_t usable = (stack_size + page - 1) & ~(page - 1);
    stack_len = usable + page; // one extra page below the stack acts as a guard

    stack_base = mmap(nullptr, stack_len, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (stack_base == MAP_FAILED) throw std::bad_alloc();
    mprotect(stack_base, page, PROT_NONE); // overflowing the stack faults instead of corrupting the heap

    uintptr_t top = reinterpret_cast<uintptr_t>(stack_base) + stack_len;
    uintptr_t sp = (top - 16) & ~uintptr_t(0xF);   // 16-byte aligned return slot
    *reinterpret_cast<uintptr_t*>(sp) = reinterpret_cast<uintptr_t>(&Scheduler::thread_entry);
    thread_ctx.rsp = sp; // ctx_switch will `ret` into thread_entry on first resume
}

Green_Threads::~Green_Threads() {
    if (stack_base) munmap(stack_base, stack_len);
}
