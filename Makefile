CXX = g++
CXXFLAGS = -std=c++17 -pthread -Wall -Wextra -O2
HEADERS = src/Random.h src/Person.h src/Snapshot.h

.PHONY: all run test clean

all: pandemic pandemic_sequential

pandemic: src/main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $< -o $@

pandemic_sequential: src/main_part_a.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $< -o $@

run: pandemic
	./pandemic

test: all
	python3 tests/test_simulation.py

clean:
	rm -f pandemic pandemic_sequential

.PHONY: demo benchmark

demo: pandemic
	python3 scripts/demo.py

benchmark: all
	python3 scripts/benchmark.py

.PHONY: wasm
wasm:
	zig c++ -target wasm32-freestanding -nostdlib -O3 -Wl,--no-entry -Wl,--export=start -Wl,--export=step -Wl,--export=region -Wl,--export=buffer -Wl,--export-memory web/model.cpp -o public/model.wasm
