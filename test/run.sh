#!/bin/bash
# Tries src/plan without the game. What has not changed is not compiled again; the tests run side by side.
set -e; cd "$(dirname "$0")/.."; B=build-test; mkdir -p $B
cat > $B/Makefile <<'M'
F := -std=c++20 -Wno-misleading-indentation -O1 -g -Wall -Wextra -fsanitize=address,undefined -MMD -MP
CORE := $(patsubst src/plan/%.cpp,build-test/%.o,$(wildcard src/plan/*.cpp))
TESTS := $(patsubst test/%.cpp,build-test/t_%,$(wildcard test/*.cpp))
all: $(TESTS)
build-test/%.o: src/plan/%.cpp
	g++ $(F) -c $< -o $@
build-test/t_%.o: test/%.cpp
	g++ $(F) -c $< -o $@
build-test/t_%: build-test/t_%.o $(CORE)
	g++ -fsanitize=address,undefined $^ -o $@
.SECONDARY:
-include $(wildcard build-test/*.d)
M
make -s -j8 -f $B/Makefile
pids=(); for t in test/*.cpp; do n=$(basename "$t" .cpp); $B/t_$n > $B/$n.txt 2>&1 & pids+=($!); done
bad=0; for p in "${pids[@]}"; do wait "$p" || bad=1; done
for t in test/*.cpp; do n=$(basename "$t" .cpp); echo "== $n"; cat $B/$n.txt; done; exit $bad
