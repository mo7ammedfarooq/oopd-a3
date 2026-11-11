CXX = g++
CXXFLAGS = -std=c++17 -pthread -Wall -Wextra -O2

TARGET = pandemic
SOURCE = main.cpp

all: $(TARGET)

$(TARGET): $(SOURCE) Person.h Simulation.h
	$(CXX) $(CXXFLAGS) $(SOURCE) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) pandemic_sequential

.PHONY: all run clean
