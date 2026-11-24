CXX = c++
CXXFLAGS = -std=c++17 -Wall -Wextra -pedantic -O2 -I.

build/tests: src/simulator.cpp src/simulator.h tests/test_main.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/simulator.cpp tests/test_main.cpp -o build/tests

test: build/tests
	./build/tests

clean:
	rm -rf build

.PHONY: test clean
