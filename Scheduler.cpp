#include "Green_Threads.hpp"
#include <functional>
#include <memory>
#include <queue>
#include "Scheduler.hpp"

// Initialize static members
queue<unique_ptr<Green_Threads>> Scheduler::thread_queue;
vector<unique_ptr<Green_Threads>> Scheduler::graveyard;
unique_ptr<Green_Threads> Scheduler::current_thread;
Context Scheduler::main_ctx{};


void Scheduler::spawn(function<void()> f) {
    thread_queue.push(make_unique<Green_Threads>(std::move(f)));
}


void Scheduler::thread_entry() {
    current_thread->func();
    current_thread->state = Green_Threads::FINISHED;
    yield();
}
void Scheduler::yield() {
    if (thread_queue.empty()) {
        ctx_switch(&current_thread->thread_ctx, &main_ctx);
        return;
    }
    auto next = std::move(thread_queue.front()); thread_queue.pop();

    Green_Threads* prev_ptr = current_thread.get();

    if (prev_ptr->state == Green_Threads::FINISHED) {
        graveyard.push_back(std::move(current_thread));
    } else {
        thread_queue.push(std::move(current_thread));
    }

    current_thread = std::move(next);

    ctx_switch(&prev_ptr->thread_ctx, &current_thread->thread_ctx);
}


void Scheduler::run() {
    if (thread_queue.empty()) return;

    current_thread = std::move(thread_queue.front()); thread_queue.pop();

    ctx_switch(&main_ctx, &current_thread->thread_ctx);

    graveyard.clear();
}

