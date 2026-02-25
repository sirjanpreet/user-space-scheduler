#ifndef SCHEDULER_HPP
#define SCHEDULER_HPP

#include <functional>
#include "Green_Threads.hpp"
#include <memory>
#include <queue>
#include <vector>

using namespace std;
class Scheduler {
public:
    static void spawn(function<void()> f);
    static void yield();
    static void run();
    static void thread_entry();
    static unique_ptr<Green_Threads> current_thread;
    

private:
    static queue<unique_ptr<Green_Threads>> thread_queue;
    static vector<unique_ptr<Green_Threads>> graveyard;
    static Context main_ctx;
};



#endif  // SCHEDULER_HPP