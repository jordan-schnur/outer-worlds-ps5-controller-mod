#!/bin/sh
# The Gate: host unit tests, Lua tests, then a cross build of the Windows DLL.
set -eu
cd "$(dirname "$0")/.."

cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/host
ctest --test-dir build/host --output-on-failure

if ls lua/tests/test_*.lua >/dev/null 2>&1; then
  for t in lua/tests/test_*.lua; do
    (cd lua && lua "tests/$(basename "$t")")
  done
fi

cmake -S . -B build/win -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake
cmake --build build/win
