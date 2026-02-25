#include <stdint.h>

typedef struct {
    uint64_t rsp; // Stack Pointer
    uint64_t r15; // Callee-saved registers (just to be safe)
    uint64_t r14;
    uint64_t r13;
    uint64_t r12;
    uint64_t rbx;
    uint64_t rbp;
} Context;

// Defined in assembly!
extern void ctx_switch(Context* old_ctx, Context* new_ctx);