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

# The game finds our functions by name or by the system DLL's ordinals, and
# the DLL must run on a machine with no compiler runtime installed.
dll=build/win/xinput1_4.dll
dump=$(x86_64-w64-mingw32-objdump -p "$dll")
for pair in XInputGetState:2 XInputSetState:3 XInputGetCapabilities:4 XInputEnable:5 \
            XInputGetBatteryInformation:7 XInputGetKeystroke:8 XInputGetAudioDeviceIds:10; do
  name=${pair%%:*}
  ord=${pair##*:}
  if ! printf '%s\n' "$dump" | grep -Eq "\+base\[ *$ord\] +[0-9a-f]+ +$name\$"; then
    echo "gate: $dll does not export $name at ordinal $ord" >&2
    exit 1
  fi
done
for ord in 100 101 102 103 104 108; do
  if ! printf '%s\n' "$dump" | grep -Eq "\+base\[ *$ord\] +[0-9a-f]+ +Export RVA"; then
    echo "gate: $dll does not export ordinal $ord" >&2
    exit 1
  fi
done
if printf '%s\n' "$dump" | grep -Ei 'DLL Name: .*(libstdc|libgcc|libwinpthread)'; then
  echo "gate: $dll depends on a compiler runtime DLL" >&2
  exit 1
fi
echo "gate: green"
