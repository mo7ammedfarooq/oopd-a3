CXX = g++
CXXFLAGS = -std=c++17 -pthread -Wall -Wextra -O2

TARGET = pandemic
SOURCE = main.cpp

all: $(TARGET) pandemic_sequential

$(TARGET): $(SOURCE) Person.h Snapshot.h
	$(CXX) $(CXXFLAGS) $(SOURCE) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) pandemic_sequential

.PHONY: all run clean test

pandemic_sequential: main_part_a.cpp Person.h Snapshot.h
	$(CXX) $(CXXFLAGS) main_part_a.cpp -o $@

test: all
	python3 tests/test_simulation.py
