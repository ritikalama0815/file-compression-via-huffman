CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra

SRC = src/main.cpp src/huffman.cpp
BIN = huff

all: $(BIN)

$(BIN): $(SRC) src/huffman.h
	$(CXX) $(CXXFLAGS) -o $(BIN) $(SRC)

clean:
	rm -f $(BIN)

.PHONY: all clean
