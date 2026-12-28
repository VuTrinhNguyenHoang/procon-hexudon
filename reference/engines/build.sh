#!/bin/bash
# Builds the three engines into engines/bin (only when a source is newer than its binary).
set -eu
cd "$(dirname "$0")"
mkdir -p bin
build() {
    local exe=bin/$1 dir=$2
    if [ ! -x "$exe" ] || [ -n "$(find "$dir" -newer "$exe" -print -quit)" ]; then
        g++ -O3 -std=c++17 -pthread -DNDEBUG "$dir/$3" -o "$exe.new"
        mv "$exe.new" "$exe"
    fi
}
build hexa4u hexa4u hexa4u.cpp
build hexa5 hexa5 hexa5.cpp
build m3 m3 solve.cpp
