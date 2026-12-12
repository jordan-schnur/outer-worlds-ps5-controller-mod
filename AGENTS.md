# OW2 DualSense

A mod that gives The Outer Worlds 2 (PC, Steam) native DualSense support. Read `docs/architecture.md` before changing anything; it fixes the module boundaries and the pipe protocol.

Before designing or tuning anything the player feels (adaptive triggers, rumble and haptics, the light bar, the controller speaker), read `docs/dualsense-design-guide.md`. It holds the rules for using those features well, taken from how other games use the controller, and a table of what this game's weapon types and states should do. Follow it, and update it when a playtest teaches us something. The owner's priorities are triggers, rumble, light bar, then speaker, and the speaker only ever plays specific sounds, never a copy of game audio.

## Core tenet: in-game menus

The IC's words (2026-12-12): "the #1 thing I hate about mods is all the stupid tweaking. a Core tenant of our project will be in game menus. Under our own heading."

- Every setting a player is meant to change lives in the game's own Options menu, under our own heading, with correct labels in our own words.
- External tools, `config.lua` and the DLL's ini are for development and testing. A player is never required to edit or run them.
- A feature that has no menu row yet is not finished for players.

## Layout

- `core/`: portable C++20, no Windows headers. Everything testable lives here.
  - `core/include/ow2ds/`: public headers.
  - `core/src/`: implementation.
  - `core/tests/`: doctest tests, one `test_<module>.cpp` per module.
- `win/`: the Windows-only layer (HID, the `xinput1_4.dll` proxy, the pipe server). Kept thin; logic belongs in `core/`.
- `lua/OW2DualSense/`: the UE4SS Lua mod. Pure logic sits in modules that plain `lua` can test from `lua/tests/test_*.lua`.
- `docs/game-recon.md`: names found in the game's executable and paks.
- `docs/dualsense-design-guide.md`: how the controller features should feel, and why.
- `docs/lua-mod.md`: what the Lua mod has confirmed in the running game and what is still a guess.

## Rules

- `scripts/gate.sh` is the Gate. Run one test binary while working: `cmake --build build/host && build/host/ow2ds_tests -tc="<name>"`.
- CMake globs `core/src/*.cpp` and `core/tests/*.cpp`. Add files; don't list them in `CMakeLists.txt`.
- Work test-first. `core/` code gets a failing doctest before the implementation.
- C++20, standard library only. No exceptions across module boundaries: parsers return `std::optional` or an error enum.
- The DLL runs inside someone's game. Nothing in it may throw out of an exported function, block the game thread on device I/O, or crash when the controller is missing or unplugged.
- Game files. Nothing from the game is committed, and nothing from the game ships, with one exception. The repo and every release stay free of extracted data, recordings (`ow2ds_trace_*.txt`, captures), the `.recon/` dumps, the game's `.usmap`, and the Oodle library.
  - The exception is the menu pak (`z_OW2DualSense_P.pak`, `.utoc`, `.ucas`). It carries edited copies of two of the game's assets, `CombinedSettingsList` and `DefaultSettings`, plus our own setting assets and tag ini, and ships prebuilt in the free public release by the IC's decision of 2026-12-12 ("We don't want people having to build the stuff themselves. It should be a one click mod install.").
  - It is a release artefact: built by `tools/menu-pak.py` from a fresh extraction, rebuilt after every game patch, put in the zip by `scripts/package.sh`, never committed.
  - Open caution: nobody has checked the publisher's policy on mods that redistribute edited game assets, and distributing it in a paid release (Patreon or otherwise) is not decided. Do not put it behind a paywall until both are settled.
- Use the terms in `GLOSSARY.md` (and its Avoid lists) in code, docs and anything players read. The working title is "Fifth Sense" (see `GLOSSARY.md`); do not rename files, the pipe, settings, tags or the repo after it.
- Comments say why, not what.
