CXX = mpicxx
CXXFLAGS = -O3 -std=c++17
SOURCES = src/main.cpp src/common.hpp src/cg.hpp

.PHONY: all
all: build/hybrid build/mpi

build:
	mkdir -p build

build/hybrid: $(SOURCES) | build
	$(CXX) $(CXXFLAGS) -fopenmp src/main.cpp -o $@

build/mpi: $(SOURCES) | build
	$(CXX) $(CXXFLAGS) src/main.cpp -o $@
