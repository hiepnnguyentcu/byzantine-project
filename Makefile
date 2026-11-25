CXX = c++
CXXFLAGS = -std=c++17 -Wall -Wextra -pedantic -O2 -I.
CORE = src/simulator.cpp src/trace.cpp src/cli.cpp
HEADERS = src/simulator.h src/trace.h src/cli.h

build/tests: $(CORE) $(HEADERS) tests/test_main.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(CORE) tests/test_main.cpp -o build/tests

test: build/tests
	./build/tests

clean:
	rm -rf build

.PHONY: test clean
