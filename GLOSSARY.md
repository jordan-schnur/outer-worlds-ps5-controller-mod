# Glossary

The project's own terms. Use them in code, docs, logs and anything a player reads; the _Avoid_ words are synonyms that have caused confusion. When a term changes, change it here first.

**Fifth Sense**:
The mod's working title for players, chosen by the Branch Director at the IC's request on 2026-12-12. It names the heading in the game's Options menu and the release. A working title only: files, the pipe, settings, tags and the repo keep their current names.
_Avoid_: DualSense (as the mod's name: that is Sony's controller), DSX

**Core DLL**:
The mod's `xinput1_4.dll`, placed beside the game's executable. It drives the controller over HID (input, rumble, audio haptics, adaptive triggers, light bar, player LEDs) and knows nothing about any one game; it works alone, without UE4SS. `docs/architecture.md`.
_Avoid_: proxy (alone), plugin, driver, the mod (when the DLL is meant)

**Game pack**:
Everything that knows one game: for The Outer Worlds 2, the UE4SS Lua mod `OW2DualSense`, its data tables, and the menu pak. It reads the game and tells the Core DLL what to do over the pipe.
_Avoid_: Lua mod (when the whole pack is meant), script, integration

**Menu pak**:
The three files `z_OW2DualSense_P.pak`, `.utoc` and `.ucas` (with the `.json` that records the game build and hashes) in `Arkansas/Content/Paks/~mods`. They add our rows to the game's Options menu. It holds edited copies of two of the game's assets, so it is built by `tools/menu-pak.py` per game build, never committed, and the one game-derived file a release ships (`AGENTS.md`, "Game files").
_Avoid_: mod pak, settings pak, the pak (alone, where the game's own paks could be meant)

**Trigger feel**:
The per-weapon program on the fire trigger that the game pack sends with a `triggerfeel` line: a kick per round for automatic fire, one per press for semi-automatic, ramps for charge weapons. It sits on top of the game's own trigger effect. Setting `[triggers] feel`.
_Avoid_: trigger profile (that is the game's own data), recoil, haptics (it is a trigger effect, not the actuators)

**Trigger break**:
The point in the fire trigger's travel where its click lets go. With `fire_at_break`, the Core DLL reports the trigger as released until the break, so the shot fires at the click. Calibrated with `ow2ds_tool trigger-cal`.
_Avoid_: threshold (the game's own press point), click point, trigger stop

**Shot kick**:
A short kick in the actuators at the trigger break for the player's own shot, timed from the trigger instead of the shot's sound or rumble, which arrive later. Settings `[haptics] shot_kick` and `shot_kick_gain` ("Shot Kick Strength" in the menu). The IC's working word was "kickback"; "Shot kick" was proposed from the setting's name on 2026-12-12 and the IC has not objected, so it stands until the IC says otherwise.
_Avoid_: kickback, recoil, shot rumble

**Audio haptics**:
The controller's voice-coil actuators driven by an audio stream (the game's sound, its rumble mixed in, shot kick, UI ticks), in `[haptics] mode = audio`. Strength: `[haptics] gain` ("Haptics Strength" in the menu).
_Avoid_: rumble (that is the classic motor emulation), vibration, HD rumble

**Rumble**:
The game's two vibration levels (`XInputSetState`), played as the DualSense's emulated motors in classic mode, or mixed into audio haptics in audio mode. Setting `[rumble]`.
_Avoid_: haptics, force feedback, vibration (in our own text; the game's menu calls it "Controller Vibration")

**Light bar state**:
A colour, cycle or rainbow the game pack shows on the light bar for something happening in the game (poisoned, healing, a gadget), taken from the game's own PS5 light bar data. The resting colour shows when no state does.
_Avoid_: light bar mode, LED effect, colour (alone)

**Observe**:
A feature setting's third value in `config.lua`, beside `true` and `false`: the feature makes all its reads and logs what it would send (`observe: would send: ...`), and sends nothing to the Core DLL. Used to check a read in the game before it is allowed to act.
_Avoid_: dry run (that is the installer's `-DryRun`), debug mode, shadow mode

**Recording**:
The trace file `ow2ds_trace_<n>.txt` a launch writes with `trace = true`: every value the game pack read, when it changed, replayable on the Mac. It is game data: never committed, never shipped. `docs/lua-mod.md`, "Recording a session".
_Avoid_: log (that is `UE4SS.log` or `ow2ds.log`), capture (the probe's reports), dump
