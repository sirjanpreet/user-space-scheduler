#include <memory>
#include <iostream>
#include <vector>
#include <functional>
#include "Green_Threads.hpp"
#include "Scheduler.hpp"


using namespace std;

Green_Threads::Green_Threads(function<void()> f) : stack(new char[4096]), func(std::move(f)), state(READY) {
    char* raw_stack = stack.get();
    uint64_t stack_top = (uint64_t)(raw_stack + 4096);
    stack_top = (stack_top & ~0xF) - 8;

    *(uint64_t*)stack_top = (uint64_t)Scheduler::thread_entry;
    
    thread_ctx.rsp = stack_top;
}
