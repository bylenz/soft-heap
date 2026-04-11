CXX := g++
CXXFLAGS := -std=c++17 -O2 -Iinclude -Wall -Wextra

SRC := src/main.cpp src/soft_heap.cpp src/binary_heap.cpp
OBJ := $(SRC:.cpp=.o)
TARGET := soft_heap

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

clean:
	-rm -f $(OBJ) $(TARGET)

run: $(TARGET)
	./$(TARGET)
