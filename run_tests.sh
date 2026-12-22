#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ "${USE_CMAKE:-0}" != 1 ]] && command -v make >/dev/null 2>&1 && command -v "${CXX:-c++}" >/dev/null 2>&1; then
    make -j4 CXX="${CXX:-c++}" test
elif command -v cmake >/dev/null 2>&1; then
    cmake -S . -B build/cmake -DCMAKE_BUILD_TYPE=Release
    cmake --build build/cmake --config Release --parallel 4
    ctest --test-dir build/cmake -C Release --output-on-failure
else
    echo "A C++17 compiler and GNU Make or CMake 3.20+ are required." >&2
    exit 1
fi
