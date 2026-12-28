.DEFAULT_GOAL := all
all: build/orbit
build:
	mkdir -p build
build/orbit build/check build/san build/anchors build/elite: | build

FLAGS=-std=c++20 -pthread -Wall -Wextra -Wpedantic -Iinclude -Isrc
SAN=-O1 -g1 -fsanitize=address,undefined -fno-sanitize-recover=all -D_GLIBCXX_ASSERTIONS -no-pie -fno-omit-frame-pointer
SRC=$(wildcard src/* include/*)
build/orbit: $(SRC)
	g++ -O3 $(FLAGS) src/*.cpp -o $@
build/check: $(SRC) tests/chain.cpp
	g++ $(SAN) $(FLAGS) -DORBIT_CHECK_SEARCH src/core.cpp tests/chain.cpp -o $@
build/san: $(SRC)
	g++ $(SAN) $(FLAGS) -DORBIT_CHECK_SEARCH src/*.cpp -o $@
build/anchors: tests/anchors.cpp $(SRC)
	g++ -O2 $(FLAGS) tests/anchors.cpp -o $@
build/elite: tests/elite.cpp $(SRC)
	g++ $(SAN) $(FLAGS) src/core.cpp tests/elite.cpp -o $@

.PHONY: all test
test: build/orbit build/anchors
	build/anchors
	python3 -B benchmark/final.py verify
	python3 -B tests/live_faults.py
