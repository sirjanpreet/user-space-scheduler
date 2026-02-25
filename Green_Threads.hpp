#ifndef GREEN_THREADS_HPP
#define GREEN_THREADS_HPP

#include <stdint.h>
#include <memory>
#include <iostream>
#include <vector>
#include <functional>

using namespace std;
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

class Green_Threads {
public:
    Green_Threads(std::function<void()> f);
    enum {READY, FINISHED} state;
    Context thread_ctx{};
    function<void()> func;

private:
    unique_ptr<char[]> stack;
};


#endif // GREEN_THREADS_HPP