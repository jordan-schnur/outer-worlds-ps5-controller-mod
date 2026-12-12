# Install guide

OW2 DualSense gives The Outer Worlds 2 (PC, Steam) native PlayStation 5 DualSense support. It talks to the controller itself, so you do not need DSX or Steam Input.

The download carries one thing built from the game: the menu pak (`z_OW2DualSense_P`, in `Arkansas/Content/Paks/~mods`), which adds the DualSense rows to the game's Options menu. It holds edited copies of two of the game's menu lists and is made for one game build; the installer warns when your game's build is different. Everything else is the mod's own. It adds a few files next to the game and removes cleanly (see [Uninstall](#uninstall)).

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
| `-NoUE4SS` | Install only the DLL: input and rumble, no triggers, light bar states or prompts. Also leaves out the menu pak. |
| `-NoMenuPak` | Leave the DualSense rows out of the game's Options menu (and remove them if an earlier install added them). |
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
- `config menu`, `config list`, `config get` and `config set` show and change the settings, live while the game runs (see [Settings](#settings)).
- `pipe` sends protocol lines to a running game, but only while the Lua mod is not connected (the command pipe takes one client); run `ow2ds_tool` with no arguments for its usage.

If `list` shows nothing, fix that before starting the game (see Troubleshooting).

## Settings

`ow2ds.ini` is created next to `xinput1_4.dll` the first time the DLL runs. There are three ways to change it:

- **The menu**: `ow2ds_tool config menu`, in a terminal in `Arkansas/Binaries/Win64/`. It lists every setting by section with its value and a line of help. Up and Down choose a setting, Left and Right change it, Enter lets you type a value, D puts the default back, S saves to `ow2ds.ini`, Q quits (asking about unsaved changes). With the game running, every change applies at once; settings marked "restart" below are stored and apply the next time the game starts. With the game closed, T tests the selected setting on the controller: a trigger setting puts a weapon click on R2 and resistance on L2 for six seconds, a light bar setting shows the light bar, a rumble setting rumbles, a haptics setting plays the haptics test. While the game runs, the menu also shows any settings the game's own pack added, under their own section, marked "from the game pack".
- **The command line**: `ow2ds_tool config list` (`-v` adds the help), `ow2ds_tool config get rumble.scale`, `ow2ds_tool config set rumble.scale 0.8`. `set` changes and saves; with the game running it also applies at once.
- **A text editor**. The DLL notices within a second when `ow2ds.ini` changes while the game runs, and applies the live settings. Saving from the tool keeps your comments and any lines it does not know.

A value that is missing, misspelled or out of range is ignored and the default is used; `ow2ds.log` names the line and what was expected. Yes/no values accept `yes`, `no`, `true`, `false`, `on`, `off`, `1` and `0`. Lines starting with `;` are comments.

The `[game]` settings are the game's own controller toggles as the Lua mod reads them; they are never saved, and either one off turns the feature off (the design guide's rule O6). The Lua mod sends them only with `game_settings = true` in its `config.lua`, which is off until it has been tested in play, so for now they stay `yes`. See "The game's own settings" below.

The table is generated from the settings table in `core/src/settings.cpp`; a unit test fails when they differ.

<!-- settings table: generated from core/src/settings.cpp -->
| Section | Key | Default | Applies | Meaning |
|---|---|---|---|---|
| `[general]` | `enabled` | `yes` | restart | Set to no to make the DLL pass everything through to the real XInput. Range: yes or no. |
| `[general]` | `log` | `yes` | restart | Write ow2ds.log next to the DLL. Range: yes or no. |
| `[general]` | `effects` | `yes` | live | Master switch for adaptive trigger effects, rumble and audio haptics: no turns all three off at once, whatever their own settings say. Range: yes or no. |
| `[input]` | `slot` | `auto` | restart | XInput slot to present the DualSense in. Range: auto, 0, 1, 2 or 3. |
| `[input]` | `touchpad_as_back` | `yes` | live | Treat the touchpad click as the Back/View button. Range: yes or no. |
| `[rumble]` | `enabled` | `yes` | live | Forward the game's vibration to the controller. Range: yes or no. |
| `[rumble]` | `scale` | `1.0` | live | Multiplier on vibration strength. Range: 0 to 2. |
| `[rumble]` | `timeout_seconds` | `0` | live | Stop vibration the game has not refreshed for this many seconds, in case it never stops it itself; 0 never times out, as XInput does. Range: 0 to 60. |
| `[lightbar]` | `enabled` | `yes` | live | Light the light bar; no keeps it dark (the player LEDs are separate). Range: yes or no. |
| `[lightbar]` | `brightness` | `1.0` | live | Brightness of every light bar colour, 0 is off and 1 full. Range: 0 to 1. |
| `[lightbar]` | `flashing` | `yes` | live | Allow cycling and rainbow light bar states; no shows a cycle's first colour steadily and a rainbow as the resting colour. Range: yes or no. |
| `[lightbar]` | `color` | `0,0,255` | live | Light bar colour when nothing else is showing (the resting colour), as red,green,blue. Range: red,green,blue, each 0 to 255. |
| `[lightbar]` | `resting` | `game` | live | Which colour rests on the light bar when no state shows: game uses the game's own default colour once the game pack has sent it (else color), custom always uses color. Range: game or custom. |
| `[lightbar]` | `player_leds` | `0` | live | Player indicator LEDs as a bit mask. Range: 0 to 31. |
| `[triggers]` | `enabled` | `yes` | live | Enable adaptive trigger effects. Range: yes or no. |
| `[triggers]` | `strength_scale` | `1.0` | live | Multiplier on every trigger effect's strength. Range: 0 to 1. |
| `[triggers]` | `resistance_scale` | `1.0` | live | Multiplier on resistance effects (weapon clicks, feedback, slopes), on top of strength_scale. Range: 0 to 1. |
| `[triggers]` | `vibration_scale` | `1.0` | live | Multiplier on trigger vibration effects (automatic fire), on top of strength_scale. Range: 0 to 1. |
| `[triggers]` | `feel` | `yes` | live | Play per-weapon trigger feel (kicks per round, charge ramps) when the game pack sends it; no: the game's own trigger effects only. The game pack has its own switch, and either one off turns it off. Range: yes or no. |
| `[triggers]` | `feel_scale` | `1.0` | live | Multiplier on what per-weapon trigger feel plays (kicks, cues, charge resistance, and a weapon's own click where the feel table gives one), on top of strength_scale. Not resistance_scale or vibration_scale. For the game's own effects only, use feel = no. Range: 0.1 to 1. |
| `[triggers]` | `fire_at_break` | `yes` | live | Tell the game the trigger is pressed only where the adaptive trigger's click lets go, so the shot lines up with the click; no: the game sees the raw trigger and fires well before the click. Range: yes or no. |
| `[triggers]` | `actuation` | `status` | live | How the break is found. status: from the controller's own report of the trigger zone and effect status, with the raw mapping as the fallback. raw: the raw mapping only. off: no actuation. Range: status, raw or off. |
| `[triggers]` | `status_zones` | `1` | live | Status method, effects without a click (melee): press this many zones past the first resisting zone. Range: 0 to 3. |
| `[triggers]` | `zone_width` | `36` | live | Raw mapping: raw trigger units (0-255) per adaptive trigger zone. The default is a fit measured on one DualSense; ow2ds_tool trigger-cal measures yours. Range: 1 to 128. |
| `[triggers]` | `zone_offset` | `-25` | live | Raw mapping: raw value of the start of zone 0; a zone starts at zone_offset + zone * zone_width. Range: -128 to 128. |
| `[triggers]` | `feedback_offset` | `18` | live | Raw mapping: steady-resistance effects (melee) report pressed this many raw units past their zone. Range: 0 to 100. |
| `[triggers]` | `pressed_value` | `scaled` | live | scaled: once pressed, the game sees min_pressed rising to 255 over the rest of the pull. full: always 255. Range: scaled or full. |
| `[triggers]` | `min_pressed` | `64` | live | The smallest value the game sees while pressed (0 is read as 1); keep it above the game's own threshold (XInput's conventional one is 30). Range: 0 to 255. |
| `[triggers]` | `max_press_point` | `235` | live | No press point is set above this raw value, so a full pull always fires. Range: 0 to 255. |
| `[haptics]` | `mode` | `audio` | restart | audio: the actuators play the game's low-frequency sound plus its rumble. classic: emulated rumble motors only. off: no rumble at all. Range: audio, classic or off. |
| `[haptics]` | `source` | `process` | restart | Where the sound comes from in audio mode: process (this game only; falls back to endpoint by itself), endpoint (everything on the default output device), or none (rumble only). Range: process, endpoint or none. |
| `[haptics]` | `gain` | `0.5` | live | Strength of the sound in the actuators. Range: 0 to 4. |
| `[haptics]` | `lowpass_hz` | `150` | restart | Sound above this frequency is not felt. Range: 40 to 1000. |
| `[haptics]` | `rumble_mix` | `1.0` | restart | Strength of the game's own rumble in the actuators in audio mode. Range: 0 to 2. |
| `[haptics]` | `rumble_low_hz` | `70` | restart | Frequency standing in for the heavy rumble motor in audio mode. Range: 20 to 500. |
| `[haptics]` | `rumble_high_hz` | `180` | restart | Frequency standing in for the light rumble motor in audio mode. Range: 20 to 500. |
| `[haptics]` | `ring_ms` | `32` | restart | How much of the game's sound may wait for the controller, in ms. Lower feels sooner; too low and the haptics drop out now and then. Range: 16 to 64. |
| `[haptics]` | `gate` | `on` | restart | off sends a filtered copy of all sound (mostly music), without the onset gate, beat lock, fatigue limit or ducking. Range: yes or no. |
| `[haptics]` | `highpass_hz` | `25` | restart | Removes sub-audible thump below this; 0 is off. Range: 0 to 200. |
| `[haptics]` | `lowpass_order` | `4` | restart | Steepness of the low-pass filter. Range: 2 or 4. |
| `[haptics]` | `ceiling` | `0.5` | restart | Largest share of full strength the sound may use; the rest is kept for the game's rumble. Not applied with gate = off. Range: 0.05 to 1. |
| `[haptics]` | `fast_attack_ms` | `1` | restart | Attack of the fast level follower that spots onsets. Range: 0 to 100. |
| `[haptics]` | `fast_release_ms` | `80` | restart | Release of the fast level follower. Range: 1 to 2000. |
| `[haptics]` | `slow_attack_ms` | `150` | restart | Attack of the slow level follower that steady sound is measured against. Range: 1 to 5000. |
| `[haptics]` | `slow_release_ms` | `1200` | restart | Release of the slow level follower. Range: 1 to 20000. |
| `[haptics]` | `onset_range` | `1` | restart | How sharp a jump must be to pass in full: larger needs a bigger jump. Range: 0.1 to 10. |
| `[haptics]` | `sustain` | `0` | restart | How much steady sound passes; raise it to feel engines and rain. Range: 0 to 1. |
| `[haptics]` | `gate_open_dbfs` | `-34` | restart | Quieter sound (dBFS) never passes. Range: -80 to 0. |
| `[haptics]` | `gate_relative_db` | `-20` | restart | Sound this many dB under the recent peak never passes. Range: -60 to 0. |
| `[haptics]` | `gate_hysteresis_db` | `6` | restart | How far under the threshold the gate shuts, in dB. Range: 0 to 24. |
| `[haptics]` | `gate_hold_ms` | `50` | restart | How long the gate holds open before it shuts. Range: 0 to 1000. |
| `[haptics]` | `peak_window_s` | `10` | restart | How slowly the recent peak used by gate_relative_db falls (a time constant in seconds). Range: 0.5 to 60. |
| `[haptics]` | `gate_attack_ms` | `1` | restart | Smoothing of the gate opening, so it never clicks. Range: 0.1 to 100. |
| `[haptics]` | `gate_release_ms` | `80` | restart | Smoothing of the gate closing. Range: 1 to 2000. |
| `[haptics]` | `beat_lock` | `on` | restart | Hold down hits that repeat at a steady musical tempo, such as a kick drum. Range: yes or no. |
| `[haptics]` | `beat_min_interval_s` | `0.25` | restart | Shortest beat treated as music (0.25 s is 240 a minute); faster repeats, such as automatic fire, pass. Range: 0.05 to 5. |
| `[haptics]` | `beat_max_interval_s` | `1.5` | restart | Longest beat treated as music (1.5 s is 40 a minute). Range: 0.05 to 5. |
| `[haptics]` | `beat_tolerance` | `0.15` | restart | How regular the intervals must be to lock a beat. Range: 0.01 to 0.5. |
| `[haptics]` | `beat_count` | `3` | restart | How many regular intervals lock a beat. Range: 2 to 8. |
| `[haptics]` | `beat_suppression` | `1` | restart | How much of a locked beat is removed. Range: 0 to 1. |
| `[haptics]` | `fatigue_threshold` | `0.35` | restart | After a long strong stretch (the average over fatigue_window_s above this share of ceiling) the sound drops by fatigue_db. Range: 0 to 1. |
| `[haptics]` | `fatigue_db` | `4` | restart | How far the fatigue limiter lowers the sound, in dB. Range: 0 to 24. |
| `[haptics]` | `fatigue_window_s` | `10` | restart | The fatigue limiter's averaging window. Range: 0.5 to 60. |
| `[haptics]` | `fatigue_attack_s` | `1` | restart | How fast the fatigue limiter lowers the sound. Range: 0.05 to 30. |
| `[haptics]` | `fatigue_release_s` | `5` | restart | How fast the fatigue limiter recovers. Range: 0.05 to 60. |
| `[haptics]` | `duck_db` | `9` | restart | While the game's own rumble plays, the sound drops by this many dB. Range: 0 to 40. |
| `[haptics]` | `duck_attack_ms` | `5` | restart | How fast the ducking starts. Range: 0 to 1000. |
| `[haptics]` | `duck_release_ms` | `150` | restart | How fast the ducking ends. Range: 1 to 5000. |
| `[haptics]` | `pause_fade_ms` | `50` | restart | Fade for the pipe's haptics pause and resume, and for the effects switch. Range: 0 to 1000. |
| `[haptics]` | `wwise_probe` | `on` | restart | Log which of the game's Wwise mixer buses exist and how loud each is (MSVC build only, once a DualSense is connected). It only measures. Range: yes or no. |
| `[haptics]` | `wwise_probe_buses` | `MasterAudioBus, New, SFX, BR, BroadcastRouter, VO, Vox, 2DVOX, 3DVOX, 2DV, PlayerHeadset, 3DV, Barks, Chatter, Conversation, LoudSpeaker, RDO, WorldRadio, Multibands, MusicMB, Verb_wu, Verb, Master Audio Bus, Music, MUS, Weapons, Weapon, Impacts, Foley, Ambience, AMB, UI` | restart | Comma-separated bus names for the Wwise probe to try, at most 48. Range: comma-separated names. |
| `[haptics]` | `drive` | `mix` | restart | mix: the actuators follow the game's whole sound, gated. buses: the same sound, let through only while the chosen Wwise buses carry a large share of it, so music and voice stay out (MSVC build only; falls back to mix). Range: mix or buses. |
| `[haptics]` | `drive_buses` | `SFX, Impacts` | restart | With drive = buses: the Wwise buses whose sound is felt, at most 8. Range: comma-separated names. |
| `[haptics]` | `drive_share_floor` | `0.15` | restart | With drive = buses: at or under this share of the game's mix, nothing is felt. Range: 0 to 1. |
| `[haptics]` | `drive_share_full` | `0.5` | restart | With drive = buses: at or over this share of the game's mix, the sound is felt in full. Range: 0 to 1. |
| `[haptics]` | `drive_attack_ms` | `2` | restart | With drive = buses: how fast the sound is let through. Range: 0 to 100. |
| `[haptics]` | `drive_release_ms` | `120` | restart | With drive = buses: how fast it is shut off again. Range: 10 to 2000. |
| `[haptics]` | `ui_ticks` | `on` | restart | With drive = buses: a light tick for each menu sound on the game's UI bus, felt in menus and while paused. Range: yes or no. |
| `[haptics]` | `ui_tick_gain` | `0.25` | restart | Strength of the menu tick. Range: 0 to 1. |
| `[haptics]` | `ui_tick_threshold` | `0.05` | restart | A UI sound quieter than this (peak, 0 to 1) does not tick. Range: 0 to 1. |
| `[haptics]` | `ui_tick_rise_db` | `9` | restart | How far a UI sound must rise above the UI bus's recent level to tick; keeps menu music and ambience out. Range: 0 to 30. |
| `[haptics]` | `shot_kick` | `on` | live | In audio mode, a kick in the actuators the moment the fire trigger's click breaks, for guns with a triggerfeel line; the shot's own sound is held down meanwhile so it is not felt twice. Range: yes or no. |
| `[haptics]` | `shot_kick_gain` | `0.8` | live | Strength of the hardest weapon's kick. Range: 0 to 1. |
| `[haptics]` | `shot_kick_floor` | `0.6` | live | Share of shot_kick_gain every kick gets, however light the weapon; the rest follows the weapon's own strength. Range: 0 to 1. |
| `[haptics]` | `shot_kick_min_hz` | `20` | live | A weapon's kick below this frequency (Hz) plays at it instead. Range: 20 to 300. |
| `[haptics]` | `shot_kick_duck_ms` | `200` | live | How long after a kick the game's sound stays held down. Range: 0 to 1000. |
| `[haptics]` | `shot_kick_duck_db` | `60` | live | How far the game's sound drops around a kick, in dB; 60 silences it. Needs gate = on. Range: 0 to 60. |
| `[haptics]` | `shot_kick_rumble_duck_db` | `60` | live | How far the game's own rumble drops around a kick, in dB; 0 leaves it, 60 silences it. Range: 0 to 60. |
| `[game]` | `rumble` | `yes` | live, not saved | The game's own vibration setting, as mirrored by the game pack; no silences rumble and audio haptics. Not saved. Range: yes or no. |
| `[game]` | `adaptive_triggers` | `yes` | live, not saved | The game's own adaptive trigger setting, as mirrored by the game pack; no releases the triggers. Not saved. Range: yes or no. |
| `[game]` | `lightbar` | `yes` | live, not saved | The game's own light bar setting, as mirrored by the game pack; no keeps the light bar dark. Not saved. Range: yes or no. |
<!-- end of settings table -->

The `[haptics]` keys from `gate` on decide which sounds reach the actuators. The defaults let through sudden hits and hold down steady sound (music, ambience, speech) and steady beats; raise `sustain` to feel steady sound such as engines, or set `gate = off` to feel everything as before.

To get the T14 behaviour back: `gate = off`, `highpass_hz = 0`, `lowpass_order = 2`, `lowpass_hz = 200`, `gain = 1.0`.

To compare the two ways of choosing what you feel, set `drive = buses` and restart the game, then `drive = mix` and restart again. With `buses` the game's own mixer decides: the sound passes only while the buses in `drive_buses` (by default `SFX` and `Impacts`) make up a large part of everything playing, so music and voices stay out even when they are loud. It needs the MSVC build and a game whose sound engine the probe recognises; otherwise, or whenever the bus levels stop, it feels the whole gated mix, like `mix`, and the log says so. The status line's `buses open` is how often the buses let the sound through. Lower `drive_share_floor` if quiet effects under music go missing; raise it if music still comes through. With `drive = buses` the menus also get a light tick for each menu sound (`ui_ticks`), even in the main menu and while paused; set `ui_ticks = off` to drop it, or lower `ui_tick_gain`. The status line counts them as `ui ticks`.

`shot_kick` (on by default) makes your own shots kick the moment the fire trigger's click breaks, instead of when the game's sound or rumble for the shot arrives. The defaults are the values the owner played and kept: `shot_kick_gain = 0.8`, `shot_kick_floor = 0.6`, and the shot's own sound and the game's rumble for it silenced (`shot_kick_duck_db = 60`, `shot_kick_rumble_duck_db = 60`) for `shot_kick_duck_ms = 200` after the kicks, so only the on-time kick is felt. Set `shot_kick = off` to feel the shot from the game's sound and rumble instead. It needs the Lua mod's `trigger_feel` (the weapon's `triggerfeel` line) and works in either `drive`. While the kick plays and for `shot_kick_duck_ms` after, the game's sound is held down by `shot_kick_duck_db` so the shot is not felt twice, and with `shot_kick_rumble_duck_db` the game's own rumble too. The `shot_kick` keys are live: change them with `ow2ds_tool config` while playing and the next shot uses them. To tune them with no game, `ow2ds_tool shot-kick` plays the kick on each pull of the right trigger, followed by a made-up late shot sound through the same mix, and prints the numbers it used; its options override `ow2ds.ini` for that run only. It cannot know whether the game really fired, so a pull the game ignores still kicks. The log's `latency` line, every 10 seconds, shows how long each path takes inside the mod.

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

On by default since T43 (`trigger_feel = true` in the Lua mod's `config.lua`, `Mods/OW2DualSense/Scripts/config.lua`; set it to `false` to turn it off). It has automatics kick once per round at their real fire rate, bursts kick once per round of the burst, and charge weapons build resistance and give a cue at full charge and on release; semi-automatics keep the game's click. It needs `triggers = true`. Feel each mode first without the game with `ow2ds_tool trigger-feel` (above). The design and every number with its source are in [trigger-feel.md](trigger-feel.md); `ow2ds.log` records each new `pipe: right trigger feel:` line (re-equipping the same weapon logs nothing new), and every pipe line that changes a trigger effect or pauses the haptics (`pipe: right trigger off`, `pipe: haptics pause`), once per change and at most 20 in 10 seconds. The Lua log (`UE4SS.log`) names each hold that starts or ends (`hold starts: pause`, `hold ends: reload`, and so on; rechambers only at `log_level = "debug"`): when a trigger goes quiet in play, look first for a hold that started and never ended, as in T37.

Each gun can also get its own kick and break, computed from its stats. On the PC with the extracted game files (Python 3, no packages):

1. Build the stats table with `tools/weapon-stats.py` (its own help gives the steps).
2. `python3 tools/trigger-feel.py build --stats weapon_stats.json -o ow2ds_feel.lua`, then copy `ow2ds_feel.lua` beside `config.lua` (next to `ow2ds_data.lua`). It prints a table of what each weapon family got.
3. Rerun both after a game patch. To try a made-up gun: `python3 tools/trigger-feel.py line --stats weapon_stats.json --fire-mode Automatic --shot-interval 0.1 --damage 40 --recoil 1.2 --weight 4` prints the `ow2ds_tool trigger-feel` command for it.

The file comes from your own copy of the game: keep it local, do not share or commit it. Without it the trigger feel still works from each weapon's fire rate alone. The formula's constants are in `tools/trigger-feel-params.json`; a weapon can be given its own numbers there under `overrides`. `[triggers] strength_scale` scales it too, and `[triggers] feel_scale` scales only what it adds (kicks, cues, per-weapon breaks); `[triggers] feel = no` turns it off from the DLL's side, live, and `[triggers] enabled = no` turns it off with the rest. Either switch off wins: `trigger_feel` in `config.lua` decides whether the Lua mod sends it at all, `[triggers] feel` whether the DLL plays it.

### The game's own settings

The game has its own Rumble, Adaptive Triggers and Light Bar settings (`bControllerRumbleEnabled`, `bControllerAdaptiveTriggersEnabled`, `bControllerLightBarEnabled` in its `GameUserSettings.ini`). On PC the last two are stored as `False` whether or not you ever changed them, and their rows may not show in the game's menu at all, so by default the mod ignores all three and `ow2ds.ini` decides.

With `game_settings = true` in the Lua mod's `config.lua` (untested; off by default), the mod reads the three settings every two seconds and follows a row once you change it in the game's menu, both ways, until you quit. A row you never touch leaves `ow2ds.ini` in charge. To turn a feature off from the game's menu, turn the row on and then off. The UE4SS log says when a row is being followed. [settings-integration.md](settings-integration.md) has the evidence, the rule's alternatives, and a probe report to send back that shows why the rows are missing.

## Uninstall

Double-click `uninstall.cmd` from the unzipped release, or do it by hand:

Delete these from `Arkansas/Binaries/Win64/`:

- `xinput1_4.dll`
- `ow2ds_tool.exe`
- `ow2ds.ini`
- `ow2ds.log`
- the `OW2DualSense` folder inside the UE4SS mods folder (`ue4ss/Mods/OW2DualSense`)

and from `Arkansas/Content/Paks/~mods/`, if they are there, the four `z_OW2DualSense_P` files (`.pak`, `.utoc`, `.ucas`, `.json`), then the `~mods` folder if it is empty.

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
