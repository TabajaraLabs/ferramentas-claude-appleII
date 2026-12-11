# Headless build (no SDL, no window): make -C headless
CXX ?= g++
SRC = ../src
OBJS = tk2000cli.o Bus.o Cpu6502.o Ram.o Rom.o Tape.o Video.o DiskII.o pch.o
CXXFLAGS = -include cstring -include cstdio -std=c++17 -O2 -Wall -Wno-unused -DTK2000_HEADLESS -Istub -I$(SRC)
tk2000cli: $(OBJS)
	$(CXX) -o $@ $(OBJS)
%.o: $(SRC)/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@
tk2000cli.o: tk2000cli.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@
clean:
	rm -f *.o tk2000cli
