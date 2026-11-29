CXX = c++
CXXFLAGS = -std=c++17 -Wall -Wextra -pedantic -O2 -I.
CORE = src/simulator.cpp src/trace.cpp src/cli.cpp
HEADERS = src/simulator.h src/trace.h src/cli.h

all: build/om build/tests build/experiments

build/om: $(CORE) $(HEADERS) src/main.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(CORE) src/main.cpp -o build/om

build/tests: $(CORE) $(HEADERS) tests/test_main.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(CORE) tests/test_main.cpp -o build/tests

build/experiments: $(CORE) $(HEADERS) src/experiments.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(CORE) src/experiments.cpp -o build/experiments

experiments: build/experiments
	./build/experiments

test: build/om build/tests build/experiments
	./build/tests
	./build/experiments
	./build/om n=4 m=1 order=attack out=build/smoke.jsonl > /dev/null
	! ./build/om n=1 m=0 order=attack out=build/bad.jsonl 2> /dev/null

clean:
	rm -rf build

.PHONY: all test clean experiments
