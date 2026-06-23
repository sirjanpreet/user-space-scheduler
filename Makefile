CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -pthread
OBJS     := main.o Scheduler.o Green_Threads.o Sync.o switch.o

green_threads: $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

switch.o: switch.s
	$(CXX) -c switch.s -o switch.o

clean:
	rm -f $(OBJS) green_threads

.PHONY: clean
