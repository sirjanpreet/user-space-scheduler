#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "green.h"

Context main_ctx;
Context thread_ctx;

void yield() {
    printf("  (Thread yields to Main)\n");
    ctx_switch(&thread_ctx, &main_ctx); // Save Thread, Restore Main
}

void thread_function() {
    printf("Thread: Step 1\n");
    yield(); // <--- The Magic happens here
    printf("Thread: Step 2\n");
    yield();
}



int main() {
    // 1. Allocate Stack
    char* stack = (char*)malloc(4096);
    
    // 2. Setup the Stack Pointer (Top of stack, 16-byte aligned)
    uint64_t stack_top = (uint64_t)(stack + 4096);
    stack_top = (stack_top & ~0xF) - 8; // Align to 16 bytes, then offset by 8

    // 3. The "Fake Return Address" Hack
    // We put the address of thread_function at the very top of the new stack.
    // Why? Because 'ret' in assembly pops the top value and jumps to it.
    *(uint64_t*)stack_top = (uint64_t)thread_function;
    
    // 4. Update the Context struct
    // We set the stack pointer to match our fake stack
    thread_ctx.rsp = stack_top;

    printf("Main: Starting thread...\n");
    ctx_switch(&main_ctx, &thread_ctx); // Go to Thread
    
    printf("Main: Back! Doing work...\n");
    
    printf("Main: Resuming thread...\n");
    ctx_switch(&main_ctx, &thread_ctx); // Go BACK to Thread
    
    printf("Main: Done.\n");
    return 0;
}