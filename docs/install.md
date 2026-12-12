# Install guide

OW2 DualSense gives The Outer Worlds 2 (PC, Steam) native PlayStation 5 DualSense support. It talks to the controller itself, so you do not need DSX or Steam Input.

No game files are included in the download and none are needed to use it. It adds a few files next to the game and removes cleanly (see [Uninstall](#uninstall)).

## Status

Read this first. The core logic (controller report parsing, rumble and trigger encoding, config parsing) is covered by unit tests, and the DLL builds with mingw-w64 and MSVC. As of this writing, nothing has been run against the real game or a real controller. Every feature below is untested in game:

| Feature | Needs UE4SS | Status |
|---|---|---|
| DualSense as the game's gamepad | no | untested in game |
| Rumble | no | untested in game |
| Adaptive triggers | yes | untested in game |
| Light bar and player LEDs | light bar states from the game need it; a fixed colour from the config does not | untested in game |
| PlayStation button prompts | yes | untested in game |

Expect rough edges, and please report what you see (include `ow2ds.log`).

## What you need

- A DualSense controller, connected over USB or Bluetooth.
- Windows, with the Steam version of The Outer Worlds 2.
- Steam Input switched off for the game. In Steam: right-click the game, Properties, Controller, then set Override to "Disable Steam Input". With Steam Input on, Steam takes over the controller and the mod sees nothing.
- DSX closed. It also holds the controller, so the two cannot share it.
- [UE4SS](https://github.com/UE4SS-RE/RE-UE4SS/releases), only for the adaptive trigger, light bar and button prompt features. Controller input and rumble work without it.

## Install

Unzip `OW2DualSense-<version>.zip` anywhere, close the game, and double-click `install.cmd`. It:

- finds the game through Steam (all library folders);
- copies in `xinput1_4.dll` and `ow2ds_tool.exe`, keeping any `xinput1_4.dll` another mod put there as `xinput1_4.dll.ow2ds-backup`;
- downloads UE4SS from the RE-UE4SS releases and applies that project's settings for this game, unless UE4SS is already installed, in which case it is left as it is;
- copies in the Lua mod, keeping a `config.lua` you edited;
- runs `ow2ds_tool list` to look for a controller.

It refuses to run while the game is open. It cannot turn off Steam Input for you; do that in Steam (game Properties, Controller, "Disable Steam Input").

Options, from a terminal in the unzipped folder (`powershell -ExecutionPolicy Bypass -File install.ps1 <options>`):

| Option | Effect |
|---|---|
| `-DryRun` | Show what would happen and change nothing. |
| `-GameDir <path>` | Use this game folder instead of looking in Steam. |
| `-NoUE4SS` | Install only the DLL: input and rumble, no triggers, light bar states or prompts. |
| `-UE4SSTag <tag>` | Which RE-UE4SS release to download. The default is `experimental-latest`, the rolling build, because its settings for this game are newer than the last stable release (`v4.0.0`) carries. |
| `-Probe` | Turn on the Lua mod's probe. |
| `-SkipCheck` | Do not run `ow2ds_tool` at the end. |
| `-Uninstall` | Remove the mod (`uninstall.cmd` does this). Add `-RemoveUE4SS` to also remove UE4SS if the installer put it there. |

### By hand

1. Download `OW2DualSense-<version>.zip`.
2. Unzip it over the game's root folder, the one that contains `Arkansas`:

   ```
   steamapps/common/TheOuterWorlds2/
   ```

   This adds, under `Arkansas/Binaries/Win64/`:
   - `xinput1_4.dll`, which the game loads in place of the system XInput.
   - `ow2ds_tool.exe`, a small checking tool (see below).
   - `ue4ss/Mods/OW2DualSense/`, the UE4SS mod. It does nothing until UE4SS is installed.

   If your UE4SS puts its mods folder somewhere else (older UE4SS releases use `Win64/Mods`), move the `OW2DualSense` folder into the mods folder your UE4SS uses.

3. Optional, for triggers, light bar and glyphs: install UE4SS from the [RE-UE4SS releases page](https://github.com/UE4SS-RE/RE-UE4SS/releases). Follow its own instructions, and use the custom game config for this game, found in that repository under `assets/CustomGameConfigs/The Outer Worlds 2`. Its settings include:

   ```
   bUseUObjectArrayCache=false
   MajorVersion=5
   MinorVersion=4
   GuiConsoleEnabled=0
   ```

   Which UE4SS build works best with this game is not confirmed. One commenter on Nexus reported a crash at start-up with UE4SS. If the game crashes at launch after you add UE4SS, remove UE4SS first; the DLL part works on its own.

4. Start the game. On first run the DLL creates `ow2ds.ini` (settings) and `ow2ds.log` beside itself.

## Check it without the game

`ow2ds_tool.exe` lets you check the controller without starting the game. Open a terminal in `Arkansas/Binaries/Win64/` and run:

```
ow2ds_tool list
ow2ds_tool monitor
echo trigger right weapon 2 5 8 | ow2ds_tool send
```

- `list` shows the controllers it can find.
- `monitor` shows the controller's input as you press buttons and move sticks.
- `send` reads command lines from standard input and sends them on. The example above gives the right trigger a click. Command lines are described in [architecture.md](architecture.md#the-pipe-protocol).
- `trigger-feel <mode> <interval_ms> [burst_count [charge_ms [amp freq kick_ms strength start end]]] [--base <effect>]` puts a base effect on the right trigger (a click at zones 4 to 6 for guns, light resistance for melee, or the effect `--base` names, for example `--base weapon 4 6 8`) with the trigger feel on top, and prints each effect it applies as you pull, with the time since the press. Try `ow2ds_tool trigger-feel automatic 100` (a kick per round at 600 rounds a minute), `automatic 66` (900 a minute: a continuous buzz), `semiautomatic 0`, `burst 80 3` and `charge 0 0 1500`. `0` means the game gave no value. To feel one weapon as the per-weapon table would play it, take the numbers from `tools/trigger-feel.py line` (below), for example `ow2ds_tool trigger-feel automatic 133 0 0 5 38 46 6 4 6`. Ctrl+C releases the trigger. See [trigger-feel.md](trigger-feel.md) for what each mode should feel like.
- `haptics-test` plays a 5-second pattern on the actuators (60 Hz left, right, both, then a sweep) through the same path the game uses, and reports what it sent.
- `haptics-capture [seconds]` captures the default output device (60 seconds by default) and prints, every second, the level before the gate, the level after it and how long the gate was open. Play a video or the game while it runs to tune the `[haptics]` keys.
- `haptics-file <file.wav>` runs a recording (16-bit or float, 48 kHz or another multiple of 3 kHz) through the whole chain to the controller, printing the gate per second first.
- While the game runs, `echo haptics gain 80 | ow2ds_tool pipe` changes the strength live; `haptics pause` and `haptics resume` silence and restore the sound-derived part.
- `pipe` is another subcommand; run `ow2ds_tool` with no arguments for its usage.

If `list` shows nothing, fix that before starting the game (see Troubleshooting).

## Settings

`ow2ds.ini` is created next to `xinput1_4.dll` the first time the DLL runs. Edit it with a text editor while the game is closed. A value that is missing, misspelled or out of range is ignored and the default is used. Yes/no values accept `yes`, `no`, `true`, `false`, `on`, `off`, `1` and `0`. Lines starting with `;` are comments.

| Section | Key | Default | Meaning |
|---|---|---|---|
| `[general]` | `enabled` | `yes` | Set to `no` to make the DLL pass everything through to the real XInput. |
| `[general]` | `log` | `yes` | Write `ow2ds.log` next to the DLL. |
| `[input]` | `slot` | `auto` | XInput slot to present the DualSense in: `auto`, or `0` to `3`. |
| `[input]` | `touchpad_as_back` | `yes` | Treat the touchpad click as the Back/View button. |
| `[rumble]` | `enabled` | `yes` | Forward game vibration to the controller. |
| `[rumble]` | `scale` | `1.0` | Multiplier on vibration strength, `0.0` to `2.0`. |
| `[rumble]` | `timeout_seconds` | `0` | Stops vibration the game has not refreshed for this many seconds, `0` to `60`. `0` never times out. |
| `[lightbar]` | `color` | `0,0,255` | Default light bar colour as `red,green,blue`, each `0` to `255`. |
| `[lightbar]` | `player_leds` | `0` | Player indicator LEDs as a bit mask, `0` to `31`. |
| `[triggers]` | `enabled` | `yes` | Enable adaptive trigger effects. |
| `[triggers]` | `strength_scale` | `1.0` | Multiplier on trigger effect strength, `0.0` to `1.0`. |
| `[triggers]` | `fire_at_break` | `yes` | Tell the game the trigger is pressed only where the adaptive trigger's click lets go, so the shot lines up with the click. `no`: the game sees the raw trigger and fires well before the click. |
| `[triggers]` | `actuation` | `status` | How the break is found. `status`: from the controller's own report of the trigger zone and effect status, with the raw mapping below as the fallback. `raw`: the raw mapping only. `off`: no actuation. `fire_at_break = no` turns all of it off. |
| `[triggers]` | `status_zones` | `1` | Status method, effects without a click (melee): press this many zones past the first resisting zone, `0` to `3`. |
| `[triggers]` | `zone_width` | `36` | The raw mapping: raw trigger units (0-255) per adaptive trigger zone, `1` to `128`. The default is a fit measured on one DualSense, not a spec. |
| `[triggers]` | `zone_offset` | `-25` | Raw value of the start of zone 0, `-128` to `128`. A zone starts at `zone_offset + zone * zone_width`. |
| `[triggers]` | `feedback_offset` | `18` | Raw mapping: steady-resistance effects (melee) report pressed this many raw units past their zone, `0` to `100`. |
| `[triggers]` | `pressed_value` | `scaled` | `scaled`: once pressed, the game sees `min_pressed` rising to 255 over the rest of the pull. `full`: always 255. |
| `[triggers]` | `min_pressed` | `64` | The smallest value the game sees while pressed, `1` to `255`. Keep it above the game's own threshold (XInput's conventional one is 30). |
| `[triggers]` | `max_press_point` | `235` | No press point is set above this raw value, so a full pull always fires. |
| `[haptics]` | `mode` | `audio` | `audio`: the controller's actuators play the game's low-frequency sound plus its rumble, as DSX's audio-to-haptics does. `classic`: emulated rumble motors only. `off`: no rumble at all. |
| `[haptics]` | `source` | `process` | Where the sound comes from in audio mode: `process` (this game only; needs Windows 10 build 20348 or later, and falls back to `endpoint` by itself), `endpoint` (everything playing on the default output device), or `none` (rumble only). |
| `[haptics]` | `gain` | `0.5` | Strength of the sound in the actuators, `0.0` to `4.0`. |
| `[haptics]` | `lowpass_hz` | `150` | Sound above this frequency is not felt, `40` to `1000`. |
| `[haptics]` | `rumble_mix` | `1.0` | Strength of the game's own rumble in the actuators in audio mode, `0.0` to `2.0`. |
| `[haptics]` | `rumble_low_hz` | `70` | Frequency standing in for the heavy rumble motor in audio mode, `20` to `500`. |
| `[haptics]` | `rumble_high_hz` | `180` | Frequency standing in for the light rumble motor in audio mode, `20` to `500`. |

The keys below decide which sounds reach the actuators. The defaults let through sudden hits and hold down steady sound (music, ambience, speech) and steady beats; raise `sustain` to feel steady sound such as engines, or set `gate = off` to feel everything as before.

| Section | Key | Default | Meaning |
|---|---|---|---|
| `[haptics]` | `gate` | `on` | `off` sends a filtered copy of all sound, without the onset gate, beat lock, fatigue limit or ducking. |
| `[haptics]` | `highpass_hz` | `25` | Removes sub-audible thump below this, `0` to `200` (`0`: off). |
| `[haptics]` | `lowpass_order` | `4` | Steepness of the low-pass: `2` or `4`. |
| `[haptics]` | `ceiling` | `0.5` | Largest share of full strength the sound may use, `0.05` to `1`; the rest is kept for the game's rumble. Not applied with `gate = off`. |
| `[haptics]` | `sustain` | `0` | How much steady sound passes, `0` to `1`. |
| `[haptics]` | `onset_range` | `1` | How sharp a jump must be to pass in full, `0.1` to `10`: larger needs a bigger jump. |
| `[haptics]` | `fast_attack_ms`, `fast_release_ms` | `1`, `80` | The fast level follower. |
| `[haptics]` | `slow_attack_ms`, `slow_release_ms` | `150`, `1200` | The slow level follower that steady sound is measured against. |
| `[haptics]` | `gate_open_dbfs` | `-34` | Quieter sound never passes, `-80` to `0`. |
| `[haptics]` | `gate_relative_db` | `-20` | Sound this far under the recent peak never passes, `-60` to `0`. |
| `[haptics]` | `gate_hysteresis_db`, `gate_hold_ms` | `6`, `50` | How far under the threshold the gate shuts, and how long it holds first. |
| `[haptics]` | `peak_window_s` | `10` | How slowly the recent peak used by `gate_relative_db` falls (a time constant in seconds), `0.5` to `60`. |
| `[haptics]` | `gate_attack_ms`, `gate_release_ms` | `1`, `80` | Smoothing of the gate's gain, so it never clicks. |
| `[haptics]` | `beat_lock` | `on` | Holds down hits that repeat at a steady musical tempo, such as a kick drum. |
| `[haptics]` | `beat_min_interval_s`, `beat_max_interval_s` | `0.25`, `1.5` | The tempo range treated as music (240 to 40 beats a minute). Faster repeats, such as automatic fire, pass. |
| `[haptics]` | `beat_tolerance`, `beat_count` | `0.15`, `3` | How regular, and for how many intervals, before a beat is locked. |
| `[haptics]` | `beat_suppression` | `1` | How much of a locked beat is removed, `0` to `1`. |
| `[haptics]` | `fatigue_threshold`, `fatigue_db` | `0.35`, `4` | After a long strong stretch (10 s average above this share of `ceiling`) the sound drops by this many dB. |
| `[haptics]` | `fatigue_window_s`, `fatigue_attack_s`, `fatigue_release_s` | `10`, `1`, `5` | The fatigue limiter's timing. |
| `[haptics]` | `duck_db`, `duck_attack_ms`, `duck_release_ms` | `9`, `5`, `150` | While the game's own rumble plays, the sound drops by this much. |
| `[haptics]` | `pause_fade_ms` | `50` | Fade for the pipe's `haptics pause` and `haptics resume`. |
| `[haptics]` | `wwise_probe` | `on` | Logs which of the game's Wwise mixer buses exist and how loud each is, once a second for five minutes, then every 30 seconds. It starts once a DualSense is connected, and only in the MSVC build. It changes nothing you feel or hear (it only measures). Diagnostic, for choosing which sounds will drive the haptics. |
| `[haptics]` | `wwise_probe_buses` | the game's mixer folder names, then common bus names | Comma-separated bus names to try, at most 48. |

To get the T14 behaviour back: `gate = off`, `highpass_hz = 0`, `lowpass_order = 2`, `lowpass_hz = 200`, `gain = 1.0`.

The rumble carriers (`rumble_low_hz`, `rumble_high_hz`) are our choice; published suggestions disagree and none was measured (see architecture.md).

Audio haptics over Bluetooth use a report format documented by the community (the SAxense and DualSenseY-v2 projects), not by Sony. It has worked on the owner's controller; it may not work on every controller firmware. If the stream fails, the DLL falls back to classic rumble and says so in `ow2ds.log`; set `mode = classic` to skip it. Over USB, the haptics play through the controller's own audio device (its speaker and headphone channels stay silent).

### Calibrating the trigger break

The game fires as soon as the trigger passes its own small threshold, long before the click of a weapon's adaptive trigger lets go, so with `fire_at_break = yes` the DLL reports the trigger as released until the break, then pressed. The first version found the break from the raw analog value against an even split of the travel into zones; the owner's play test (2026-12-11) found it fired before the resistance. The pad itself reports where the trigger is: with each input report, a status byte per trigger (zone 0-9 and an effect status), so `actuation = status` (the default) presses a Weapon effect when the pad says the click has snapped and releases it when the pad says the trigger is back before the click. Effects without a click (melee, ramps) press `status_zones` zones into the resistance. The raw mapping stays as the fallback, used when the pad's byte is not believable (zero for about a second of pulling, or the idle value, meaning the effect is not applied) and a full pull always fires.

To see what your pad reports, close the game and run, with the pad connected:

```
ow2ds_tool trigger-cal right weapon 4 6 4
```

That applies the effect (the same arguments as on the pipe; `left` works too) and prints the raw trigger as you pull, one line per few units or per change of the pad's status, with the pad's status byte and the raw press and release points marked. Pull slowly, then let go and press Ctrl+C. It releases the trigger and prints a summary: the raw range each status and zone was seen over. That is the measured zone-to-travel mapping; if it differs from `zone_width` and `zone_offset` in `ow2ds.ini` (raw = offset + zone * width), tell us the numbers. `ow2ds_tool monitor` shows the same status bytes beside L2 and R2. In the game, `ow2ds.log` records, once per effect, the actuation method, the raw fallback points, and after a pull the same summary (`right trigger travel: ...`), so a play session also calibrates the fallback.

### Per-weapon trigger feel

Off by default. In the Lua mod's `config.lua` (`Mods/OW2DualSense/Scripts/config.lua`) set `trigger_feel = true` to have automatics kick once per round at their real fire rate, bursts kick once per round of the burst, and charge weapons build resistance and give a cue at full charge and on release; semi-automatics keep the game's click. It needs `triggers = true`. Confirm the break point first (the shot should land on the click) with it off, then turn it on. Feel each mode first without the game with `ow2ds_tool trigger-feel` (above). The design and every number with its source are in [trigger-feel.md](trigger-feel.md); `ow2ds.log` records each weapon's `trigger feel` line.

Each gun can also get its own kick and break, computed from its stats. On the PC with the extracted game files (Python 3, no packages):

1. Build the stats table with `tools/weapon-stats.py` (its own help gives the steps).
2. `python3 tools/trigger-feel.py build --stats weapon_stats.json -o ow2ds_feel.lua`, then copy `ow2ds_feel.lua` beside `config.lua` (next to `ow2ds_data.lua`). It prints a table of what each weapon family got.
3. Rerun both after a game patch. To try a made-up gun: `python3 tools/trigger-feel.py line --stats weapon_stats.json --fire-mode Automatic --shot-interval 0.1 --damage 40 --recoil 1.2 --weight 4` prints the `ow2ds_tool trigger-feel` command for it.

The file comes from your own copy of the game: keep it local, do not share or commit it. Without it the trigger feel still works from each weapon's fire rate alone. The formula's constants are in `tools/trigger-feel-params.json`; a weapon can be given its own numbers there under `overrides`. `[triggers] strength_scale` scales it too; `[triggers] enabled = no` turns it off with the rest.

The game has its own settings for adaptive triggers, light bar and rumble (`bControllerAdaptiveTriggersEnabled`, `bControllerLightBarEnabled`, `bControllerRumbleEnabled` in its `GameUserSettings.ini`). If a feature does nothing, check those too.

## Uninstall

Double-click `uninstall.cmd` from the unzipped release, or do it by hand:

Delete these from `Arkansas/Binaries/Win64/`:

- `xinput1_4.dll`
- `ow2ds_tool.exe`
- `ow2ds.ini`
- `ow2ds.log`
- the `OW2DualSense` folder inside the UE4SS mods folder (`ue4ss/Mods/OW2DualSense`)

Then turn Steam Input back on for the game if you want it.

## Troubleshooting

The log is `ow2ds.log`, next to `xinput1_4.dll` in `Arkansas/Binaries/Win64/`. Look there first, and attach it to any bug report.

**The game does not see the controller.**
- Steam Input is still on for the game. Turn it off (see "What you need").
- DSX, or another program that grabs the controller, is running. Close it.
- Run `ow2ds_tool list`. If the controller is not listed, the problem is between Windows and the controller, not the game.
- Check `enabled` in `ow2ds.ini` is not `no`.

**An Xbox pad is also connected.** The DualSense takes the first XInput slot, and calls for the other slots go to the real XInput, so the Xbox pad can still work, but it will not be player one. Set `slot` in `ow2ds.ini` to choose, or unplug the other pad.

**Bluetooth.** Pair the controller in Windows Bluetooth settings first. Give it a few seconds after connecting before starting the game. If Bluetooth misbehaves, try a USB cable to see whether the problem is the wireless connection; USB is the better-understood path while this mod is untested in game.

**Triggers, light bar or button prompts do nothing.** These need UE4SS with the `OW2DualSense` mod loaded. Check that UE4SS is installed and that its log shows the mod starting. Input and rumble work without it.

**The game crashes at launch after installing UE4SS.** Remove UE4SS (keep the DLL); see the note in Install.

## Build from source

Use the zip from the GitHub Actions build for playing. It is compiled with MSVC. The mingw-w64 cross build that `scripts/gate.sh` makes is for checking that the code compiles: Windows Defender's heuristics flagged its `ow2ds_tool.exe` as `Trojan:Win32/Bearfoos.A!ml` on the one PC it was tried on, and passed the MSVC build of the same source.

You need `cmake`, `ninja`, `lua` (5.4) and `x86_64-w64-mingw32-g++` (mingw-w64). Then:

```sh
scripts/gate.sh
```

This builds and runs the unit tests and Lua tests on your machine, then cross-builds the Windows DLL into `build/win`. To make the zip from a finished Windows build:

```sh
scripts/package.sh build/win
```

It writes `dist/OW2DualSense-<version>.zip`. `scripts/package.sh --self-test` checks the zip layout against a fake tree. The GitHub workflow in `.github/workflows/build.yml` also builds with MSVC and uploads the zip as an artifact.

See [architecture.md](architecture.md) for how the pieces fit and [lua-mod.md](lua-mod.md) for the UE4SS mod.

## License and credits

MIT, see `LICENSE`.

- Trigger effect encoding follows the gist by Nielk1 (MIT).
- SDL and the Linux `hid-playstation` driver were used as protocol references.
- Unit tests use doctest, by Viktor Kirilov (MIT), in `third_party/doctest`.
