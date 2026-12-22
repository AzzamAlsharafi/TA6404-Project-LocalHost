#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ "${USE_CMAKE:-0}" != 1 ]] && command -v make >/dev/null 2>&1 && command -v "${CXX:-c++}" >/dev/null 2>&1; then
    make -s -j4 CXX="${CXX:-c++}" build/local_lab
    exec ./build/local_lab
elif command -v cmake >/dev/null 2>&1; then
    cmake -S . -B build/cmake -DCMAKE_BUILD_TYPE=Release
    cmake --build build/cmake --config Release --target local_lab --parallel 4
    if grep -q '^CMAKE_CONFIGURATION_TYPES:[^=]*=.' build/cmake/CMakeCache.txt; then exec ./build/cmake/Release/local_lab; fi
    exec ./build/cmake/local_lab
else
    echo "A C++17 compiler and GNU Make or CMake 3.20+ are required." >&2
    exit 1
fi
