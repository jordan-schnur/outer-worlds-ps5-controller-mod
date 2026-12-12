# OW2 DualSense

A mod that gives The Outer Worlds 2 (PC, Steam) native DualSense support. Read `docs/architecture.md` before changing anything; it fixes the module boundaries and the pipe protocol.

## Layout

- `core/`: portable C++20, no Windows headers. Everything testable lives here.
  - `core/include/ow2ds/`: public headers.
  - `core/src/`: implementation.
  - `core/tests/`: doctest tests, one `test_<module>.cpp` per module.
- `win/`: the Windows-only layer (HID, the `xinput1_4.dll` proxy, the pipe server). Kept thin; logic belongs in `core/`.
- `lua/OW2DualSense/`: the UE4SS Lua mod. Pure logic sits in modules that plain `lua` can test from `lua/tests/test_*.lua`.
- `docs/game-recon.md`: names found in the game's executable and paks.

## Rules

- `scripts/gate.sh` is the Gate. Run one test binary while working: `cmake --build build/host && build/host/ow2ds_tests -tc="<name>"`.
- CMake globs `core/src/*.cpp` and `core/tests/*.cpp`. Add files; don't list them in `CMakeLists.txt`.
- Work test-first. `core/` code gets a failing doctest before the implementation.
- C++20, standard library only. No exceptions across module boundaries: parsers return `std::optional` or an error enum.
- The DLL runs inside someone's game. Nothing in it may throw out of an exported function, block the game thread on device I/O, or crash when the controller is missing or unplugged.
- Never commit game files, extracted assets or the `.recon/` string dumps.
- Comments say why, not what.
