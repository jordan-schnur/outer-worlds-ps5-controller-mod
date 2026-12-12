# OW2 DualSense

Working title: **Fifth Sense**. The name is not final; the repo, files and settings keep their current names.

Native PS5 DualSense support for The Outer Worlds 2 on PC (Steam). No DSX and no Steam Input: the mod talks to the controller over HID itself, over USB or Bluetooth. The one thing in the download built from the game is the small menu pak that adds the DualSense rows to the game's Options menu (see `docs/install.md`).

- Controller input and rumble through a drop-in `xinput1_4.dll`.
- Adaptive triggers and light bar, driven from the profiles and light bar states the game already ships for PS5 (needs UE4SS).
- PlayStation button prompts from the glyph set already in the game files (needs UE4SS).

## Status

Early. The core logic is unit-tested and the DLL builds with mingw-w64 and MSVC, but nothing has been run against the real game or a real controller yet. Every feature is untested in game.

## Install

Unzip `OW2DualSense-<version>.zip` anywhere, close the game and double-click `install.cmd`; it finds the game, copies the mod in and sets up UE4SS. Then turn off Steam Input for the game (Properties, Controller, "Disable Steam Input"), and close DSX. Full steps, UE4SS setup, the `ow2ds.ini` settings, troubleshooting and uninstall are in [docs/install.md](docs/install.md).

## More

- [docs/install.md](docs/install.md): install, settings, troubleshooting.
- [docs/architecture.md](docs/architecture.md): how the DLL, the pipe protocol and the Lua mod fit together.
- [docs/lua-mod.md](docs/lua-mod.md): the UE4SS Lua mod.

## Build

```sh
scripts/gate.sh
```

Runs the unit tests and Lua tests, then cross-builds the Windows DLL with mingw-w64. Needs `cmake`, `ninja`, `lua` and `x86_64-w64-mingw32-g++`. See the install guide for packaging.

## License

MIT. `third_party/doctest` is MIT, by Viktor Kirilov. Credits (Nielk1's trigger effect gist, SDL, the Linux `hid-playstation` driver) are in [docs/install.md](docs/install.md#license-and-credits).
