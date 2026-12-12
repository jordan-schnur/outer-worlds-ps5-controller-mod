# OW2 DualSense

Native PS5 DualSense support for The Outer Worlds 2 on PC (Steam). No DSX and no Steam Input: the mod talks to the controller over HID itself.

- Input and rumble through a drop-in `xinput1_4.dll`.
- Adaptive triggers and light bar driven by the trigger profiles and light bar states the game already ships for PS5.
- PlayStation button prompts from the glyph set already in the game files.

Status: in development. See `docs/architecture.md`.

## Build

```sh
scripts/gate.sh
```

This runs the unit tests on the build machine and cross-builds the Windows DLL with mingw-w64. It needs `cmake`, `ninja`, `lua` and `x86_64-w64-mingw32-g++`.

## License

MIT. `third_party/doctest` is MIT, by Viktor Kirilov.
