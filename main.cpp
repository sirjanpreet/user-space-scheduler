#include "Scheduler.hpp"
#include <iostream>
#include <functional>
using namespace std;
int main() {
    Scheduler::spawn([] {
        std::cout << "Thread 1: Step A\n";
        Scheduler::yield(); 
        std::cout << "Thread 1: Step B\n";
    });


    Scheduler::spawn([] {
        std::cout << "Thread 2: Step A\n";
        Scheduler::yield(); 
        std::cout << "Thread 2: Step B\n";
    });


        std::cout << "Main: Starting Scheduler...\n";
        Scheduler::run(); 
        std::cout << "Main: All threads finished!\n";

    return 0;
}