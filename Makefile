CXX ?= g++
CXXFLAGS ?= -O3 -std=c++17 -Wall -Wextra -pedantic

all: balatro_cli

balatro_cli: balatro_cli.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

clean:
	rm -f balatro_cli
