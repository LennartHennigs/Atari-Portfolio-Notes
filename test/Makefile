# Host tests of the Portfolio programs in TOOLS/: the real .COM files in an 8086 emulator.   make -C test [run|mutate|sync|clean]
CXX      ?= clang++
CXXFLAGS ?= -std=c++17 -O2 -g -Wall -Wno-deprecated-declarations -Wno-unused-function
INC      := -Ishim
DEFS     := -DESP8266
REPO     := $(abspath ..)
CXXFLAGS += -DREPO_DIR='"$(REPO)"'
SRCS     := tests.cpp tests_tools.cpp sim.cpp
OBJS     := $(patsubst %.cpp,build/%.o,$(SRCS))

run: tools_tests
	./tools_tests
tools_tests: $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $@
build/%.o: %.cpp Makefile
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(INC) $(DEFS) -MMD -MP -c $< -o $@
-include $(OBJS:.o=.d)

# Reverse tests: put known bugs into a temporary copy of the code; each must make a test fail (test/mutate.py).
mutate:
	python3 -I mutate.py
# Each .COM must be what its source assembles to (NASM; BIOSVER: A86 under DOSBox-X, see TOOLS/a86-build.sh).
sync:
	../TOOLS/boot/build.sh --check
	../TOOLS/4dip/build.sh --check
	../TOOLS/tsrs/build.sh --check
	../TOOLS/isfragd/build.sh --check
	../TOOLS/biosver/build.sh --check
clean:
	rm -rf build tools_tests tools_tests.dSYM

.PHONY: run mutate sync clean
