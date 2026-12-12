# Architecture

## What the mod is

Two parts, and the first works without the second.

1. **`xinput1_4.dll`**, a proxy DLL placed beside the game's executable. The game imports XInput by that name, so Windows loads ours. It finds a DualSense over HID (USB or Bluetooth), presents it to the game as an XInput pad, turns the game's rumble into DualSense rumble, and drives the light bar, player LEDs and adaptive triggers. Calls for any slot the DualSense does not occupy go to the real system DLL, so Xbox pads keep working.
2. **`OW2DualSense`**, a UE4SS Lua mod. The PC build ships the PS5 version's trigger profiles, light bar states and PlayStation glyphs but never sends them anywhere. The Lua mod reads them, follows the player's weapon and status, and tells the DLL what the triggers and light bar should do. It also switches button prompts to the PlayStation set.

No DSX, no Steam Input and no compiled UE4SS mod.

## Why not a UE4SS C++ mod

Building one needs UE4SS's Unreal headers, which sit in a private repository open only to GitHub accounts linked to Epic Games. The Lua mod needs no build, and the proxy DLL needs nothing from UE4SS.

## Modules

```
core/   portable, unit-tested
  protocol         HID input report -> ControllerState; OutputState -> HID output report (USB and Bluetooth, CRC32)
  trigger_effects  Sony-style trigger effects -> the 11-byte TriggerEffect block
  actuation        raw trigger + current effect -> the trigger value the game sees (fire at the break)
  trigger_program  base effect + how the weapon fires + press edges + clock -> the effect on the trigger now
                   (per-round kicks, charge ramps; docs/trigger-feel.md); trigger_feel_tuning holds its numbers
  trigger_line_log which pipe lines changed a trigger or the haptics pause, for the log
  xinput_map       ControllerState -> XInput gamepad; XInput vibration -> rumble bytes
  config           the Config struct; parse_config and default_config_text come from settings
  settings         the one table of user settings: ini parsing, defaults text, validation,
                   values as text, menu steps, saving into an existing ini, the install.md table
  settings_protocol  set/get/list/save/reload/describe/define lines and their answers
  setting_rows       a setting as plain data (the menu's rows), and the rows a game pack defines
  command          one pipe line -> a Command
  lightbar         Solid, TwoStateCycle and Rainbow light bar animation over time
  device           one controller: reads reports, holds the latest ControllerState, sends OutputState changes
  haptics_dsp      filters, downmix, decimate to 3 kHz, upsample, soft limit, mix
  haptics_gate     the audio-to-haptics processor: onset gate with beat lock, fatigue limiter, ducking, pause fade
  haptics_tuning   every [haptics] knob of the gate, with its source
  wav              WAV reader for ow2ds_tool haptics-file
  rumble_synth     XInput motor levels -> continuous waveforms for the actuators
  haptics_ring     lock-free frames from the capture thread to the haptics sender, decaying on underrun
  haptics_pattern  the haptics-test pattern
  shot_kick        [haptics] shot_kick: fire-trigger edges -> kick trains, the seqlock box, latency stats
  game_mix         the haptics sender's mix for the game (sound, rumble, shot kick, UI tick), the ring
                   reader and its [haptics] ring_ms target, and ow2ds_tool shot-kick's made-up late sound
  ui_ticks         [haptics] ui_ticks: onsets on the UI bus -> a short tick
  bus_drive        [haptics] drive = buses: bus share -> smoothed gain, the probe's bus plan
  wwise_probe      bus name lists, Wwise IDs (FNV-1), settings plausibility, the lock-free bus meter
win/    Windows only, thin
  hid_transport    find, open, read and write the DualSense
  proxy            the XInput exports and the forwarders to the system DLL
  runtime          the worker thread: discovery, input, state reports, haptics start and fallback
  pipe_server      \\.\pipe\ow2ds and \\.\pipe\ow2ds-settings
  audio_capture    WASAPI loopback of the game's sound (process, else default endpoint)
  wwise_api        the game's own Wwise 2021.1 API, from its executable's exports; SEH-guarded calls under MSVC
  bus_probe        [haptics] wwise_probe: bus metering callbacks, logged levels
  haptics          the haptics senders: Bluetooth 0x32 reports, USB actuator channels
lua/OW2DualSense/  UE4SS Lua mod
```

Shared types are `ControllerState` (`ow2ds/controller_state.h`) and `OutputState` (`ow2ds/output_state.h`).

## The pipe protocol

The DLL serves the named pipe `\\.\pipe\ow2ds`. A client writes ASCII lines ending in `\n`. Traffic is one-way, client to DLL; the settings lines below can also be sent on a second pipe, which answers them (see "Settings over the pipe"). Tokens are separated by single spaces. Numbers are decimal. A line the DLL cannot parse is logged and ignored; it never changes state and never fails the connection. When the client disconnects, the DLL behaves as if it received `reset`.

| Line | Meaning |
|---|---|
| `hello 1` | Protocol version. Optional. |
| `trigger <side> off` | Release the trigger. |
| `trigger <side> feedback <position> <strength>` | Resistance from `position` (0-9) on, `strength` 0-8. |
| `trigger <side> weapon <start> <end> <strength>` | A click between `start` (2-7) and `end` (`start`+1 to 8), `strength` 0-8. |
| `trigger <side> vibration <position> <amplitude> <frequency>` | Vibrates from `position` (0-9) on, `amplitude` 0-8, `frequency` in Hz 0-255. |
| `trigger <side> slope <startPos> <endPos> <startStrength> <endStrength>` | Resistance ramping between two positions; `startPos` 0-8, `endPos` from `startPos`+1 to 9, strengths 1-8. |
| `trigger <side> multifeedback <s0> ... <s9>` | Ten zone strengths, each 0-8. |
| `trigger <side> multivibration <frequency> <a0> ... <a9>` | Frequency in Hz, then ten zone amplitudes 0-8. |
| `triggerfeel <side> <mode> <interval_ms> [<burst_count> [<charge_ms>]]`, or with all of `<burst_count> <charge_ms> <amp> <freq> <kick_ms> <strength> <start> <end>` | How the equipped weapon fires, for the trigger program (`docs/trigger-feel.md`). `mode` is `semiautomatic`, `automatic`, `burst`, `charge`, `burstcharge` or `melee`; `interval_ms` 0-10000 is the time between rounds (for bursts, within the burst), `burst_count` 0-20, `charge_ms` 0-30000 the time to full charge. The six per-weapon numbers come from a feel table: kick `amp` 0-8 (capped at 6), `freq` 0-255 Hz, `kick_ms` 0-100; the armed click's `strength` 0-8 and its `start` and `end` zones 0-9, applied over a Weapon base (zones clamped valid) or, strength only and capped at 4, a Feedback base. 0 means not known and the program uses its default. Counting the verb, 4 to 6 tokens, or exactly 12. The program runs on top of the side's `trigger` effect, which stays the base: a `trigger <side> off` (reload, empty, holster) makes it yield at once. Without this line the DLL behaves as before. |
| `triggerfeel <side> off` | Stops the trigger program; the side's `trigger` effect applies unchanged. |
| `lightbar solid <r> <g> <b>` | 0-255 each. |
| `lightbar cycle <r1> <g1> <b1> <r2> <g2> <b2> <seconds>` | Fades between two colours; one full cycle takes `seconds` (decimal, greater than 0). |
| `lightbar rainbow <seconds>` | Hue cycle. |
| `lightbar reset` | Back to the resting colour. |
| `lightbar resting <r> <g> <b>` | The game's own resting colour, 0-255 each, shown on `lightbar reset` (and at once if the bar is resting) unless `[lightbar] resting = custom`, in which case `[lightbar] color` rests. |
| `playerleds <mask>` | 0-31. |
| `micled <off|on|pulse>` | |
| `haptics pause` | Silences the audio-derived haptics (fade over `pause_fade_ms`), for menus, conversations and loading. The game's own rumble is unaffected. |
| `haptics resume` | Undoes `haptics pause`. |
| `haptics gain <percent>` | Strength of the audio-derived haptics, `0`-`400` percent, replacing `[haptics] gain` until the game restarts. For live tuning. |
| `reset` | Both triggers off and both trigger programs stopped, light bar reset, haptics resumed. |
| `set <section>.<key> <value>` | Changes a setting of `ow2ds.ini` (the table in `docs/install.md`): live ones apply at once, restart ones are stored for `save`. The value runs to the end of the line and may hold spaces. An invalid value changes nothing. Not saved to the file until `save`. |
| `get <section>.<key>` | Answered on the settings pipe only. |
| `list` | Answered on the settings pipe only. |
| `save` | Writes the current settings into `ow2ds.ini`, keeping its comments and unknown lines. |
| `reload` | Re-reads `ow2ds.ini` (the DLL also does this by itself within a second of the file changing). |
| `define <section>.<key> <type> <range> <default> <description>` | Adds a setting of the game pack's own (see "Settings a game pack defines"). |
| `describe` | Answered on the settings pipe only. |

`<side>` is `left`, `right` or `both`.

### Settings over the pipe

`\\.\pipe\ow2ds-settings` is a second, duplex pipe for `ow2ds_tool config` and its menu. It exists because the command pipe takes one client at a time and the Lua mod holds it for the whole session; and the command pipe stays one-way because its client, the Lua mod, never reads, so replies there would fill the pipe and stall it. The settings pipe is local only, one client at a time, and accepts only the settings lines (`set`, `get`, `list`, `save`, `reload`, `describe`, `define`) and `hello <n>`; a device command gets `error device commands go to \\.\pipe\ow2ds`, and a disconnect changes nothing. Each line gets answers, one per line:

| Request | Answer |
|---|---|
| `hello <n>` | `hello 2` |
| `get <id>` | `value <id> <value>` or `error <id> <reason>` |
| `set <id> <value>` | `ok <id> <value as stored> live` or `... restart`, or `error <id> <reason>` (nothing changed) |
| `list` | one `value <id> <value>` per setting, in table order, then the game pack's, then `end` |
| `describe` | one `row <id> <type> <apply> <origin> <range> <default> <description>` per setting, in the same order, then `end`. `type`: `bool`, `int`, `float`, `choice`, `color` or `list`; `apply`: `live`, `restart` or `session` (never saved); `origin`: `core` or `pack`; `range`: `<min>..<max>`, `a\|b\|c` or `-`; `default`: `%20` for a space, `%25` for `%`. The menu builds itself from this answer. |
| `define ...` | `ok define <id>` or `error define <reason>` |
| `save` | `ok save` or `error save <reason>` |
| `reload` | `ok reload <number of settings changed>` or `error reload <reason>` |
| anything else | `error ...` |

On the command pipe the same settings lines are applied without an answer, and errors go to `ow2ds.log`. That is how the Lua mod mirrors the game's own toggles (`set game.rumble no`), when its `game_settings` flag is on ([settings-integration.md](settings-integration.md)).

### Settings a game pack defines

The DLL is meant to serve many games, so its own settings describe only controller behaviour, and nothing in the registry, the settings verbs or the menu names a game. A setting that makes sense for one game belongs to that game's pack (today the Lua mod), which adds it at runtime:

```
define mygame.aim_rumble float 0..2 1.0 Rumble when aim assist locks on.
define mygame.style choice soft|hard soft How the triggers feel.
```

- **Shape.** The id is `<section>.<key>`, each 1 to 32 of `a-z`, `0-9` and `_`. The section must be the pack's own: a section the DLL uses (`general`, `rumble`, `game` and so on) is refused, so a pack cannot shadow or reshape the DLL's settings. Types are `bool`, `int`, `float`, `choice` and `color`; a range is `<min>..<max>` for numbers, `a|b|c` (2 to 16) for a choice and `-` otherwise; the default must be valid; the description is one line of at most 200 characters. At most 64 rows. Every pack row is `live`.
- **Values.** A new row takes its saved value from `ow2ds.ini` (its own section), if valid, else the default. Redefining a row with the same type and range keeps its value. `get`, `set`, `list` and `describe` cover pack rows like the DLL's, `save` writes them into their section with the description as a comment, and `reload` re-reads them. The menu shows them under their section, marked "from the game pack".
- **Lifetime.** The DLL forgets pack rows when it restarts, so a pack sends its `define` lines each time it connects, before anything that depends on them. Without the game the tool cannot know a pack's rows; their saved lines in `ow2ds.ini` are kept untouched.
- **Handing a change back to the pack: designed, not built.** The command pipe is one-way, and a UE4SS Lua mod cannot read a pipe without blocking the game thread. The plan: whenever a pack value changes (a `set` from the menu, a `reload`), the DLL rewrites a small file beside itself, `ow2ds_pack.txt`, with one `value <id> <value>` line per pack row, by the same write-then-rename as `save`; the pack reads it every couple of seconds (a few hundred bytes) and acts on the values. Until then the DLL logs each change, and a pack can read its saved values from `ow2ds.ini` at start.

The trigger effects are the six Sony effects (Feedback, Weapon, Vibration, SlopeFeedback, MultiplePositionFeedback, MultiplePositionVibration). They match the game's `EAdaptiveTriggerProfileType` one for one, so the Lua mod forwards the game's own numbers unchanged. An out-of-range argument makes the whole line invalid.

## Threads

All of them are the mod's own; none is a game thread.

| Thread | Does |
|---|---|
| worker | Discovery, input reports, state reports (0x02/0x31), starting and stopping the haptics sender, the log's status line. |
| pipe | Serves `\\.\pipe\ow2ds`, posts commands to the worker, applies settings lines. |
| settings pipe | Serves `\\.\pipe\ow2ds-settings`: answers settings lines, writes `ow2ds.ini` on `save`. |
| capture | With `[haptics] mode = audio`: captures the game's sound, filters it to 3 kHz haptic frames, pushes them into the ring. |
| wwise probe | With `[haptics] wwise_probe` or `drive = buses`, started by the worker the first time a DualSense attaches (with no pad the DLL stays a pass-through), MSVC builds only: waits for the game's Wwise sound engine, registers bus metering callbacks, logs the levels (with `wwise_probe`) and leaves them for the capture thread (with `drive = buses`). If the game registered its own metering callback on one of these buses, ours would replace it (Wwise keeps one per bus); whether it does is unverified. Wwise calls its callback on Wwise's own audio thread, where it only copies levels into atomics. |
| haptics sender | Per connection, in audio mode. Bluetooth: one 0x32 report every 10.667 ms, paced from the performance counter. USB: renders channels 3 and 4 of the pad's audio endpoint (1 and 2 stay silent). Mixes ring frames with the game's synthesized rumble. |

**Live settings.** The `Runtime` holds the current settings under their own lock, which no game thread takes. The two pipe threads change them (`set`, `reload`, `save` reads them); the worker re-reads `ow2ds.ini` when its write time changes (checked once a second). Each change bumps a generation counter; the worker, on its next tick, copies the settings and hands them to `Device::set_config`, which re-scales the current trigger effects from what the client last asked for, re-presents the light bar and takes the new rumble timeout and haptics gain, and publishes the two settings game threads need (`touchpad_as_back`, rumble enabled and scale) under the pad lock. Settings marked "restart" in the table (slot, haptics mode and source, the haptics chain's filters and gate, the Wwise probe) are stored and saved but only read at start-up from the `Runtime`'s start-up copy: the capture and sender threads build their filters from them once.

**Who writes to the device.** Two threads write to the HID handle: the worker (state reports) and, over Bluetooth, the haptics sender (0x32 reports). `HidTransport::write` serializes them with a lock, so one write is in flight at a time with the transport's own OVERLAPPED and event. The worker stops the sender, waiting for its thread, before it closes the transport. The process-exit write in `DllMain` is the only other writer, and only once every other thread is gone.

**The audio-to-haptics chain.** A plain filtered copy of the game's mix is what studios found does not work and what the owner's first run felt as "mostly just music" (`docs/research/haptics.md`, sections 0 and 3.2). So only sudden energy reaches the actuators:

```
capture (48 kHz) -> high-pass 25 Hz -> low-pass 150 Hz, 4th order -> decimate to 3 kHz
  -> onset gate: fast envelope (1 ms / 80 ms) against slow (150 ms / 1.2 s);
     gain = (fast/slow - 1) / onset_range, floored at `sustain` (default 0);
     level gate at -34 dBFS and -20 dB under the recent peak (10 s decay), 6 dB hysteresis, 50 ms hold;
     beat lock: onsets repeating at a steady musical tempo (0.25-1.5 s apart, three
     intervals within 15%) are held down until the pattern breaks
  -> [drive = buses] x bus gain: the chosen Wwise buses' RMS share of the master bus,
     0 at drive_share_floor (0.15) to 1 at drive_share_full (0.5), 2 ms / 120 ms;
     1 when the bus levels stop for 250 ms or the chosen buses never meter
  -> ring -> sender: strength (gain 0.5) under a 0.5 ceiling -> fatigue limiter
     (10 s RMS over 0.35 of the ceiling lowers it 4 dB) -> pause fade -> ducked 9 dB while the game rumbles
  -> + synthesized rumble -> limiter -> 0x32 report or USB channels 3-4
```

`[haptics] gate = off` restores the mirrored chain. `[haptics] drive = buses` (`core/src/bus_drive.cpp`) lets the game's own mixer choose what is felt: the Wwise probe's metering callbacks leave each bus's latest frame RMS and a running frame count in lock-free meters, and the capture thread reads them once per captured packet. Wwise meters about 47 frames a second (1024 samples at 48 kHz), too coarse to make a hit from, so the levels only gate the captured sound, which keeps its own timing and texture. Wwise meters a frame as it mixes it, ahead of the captured sound by the output latency (not measured), so the gain opens fast and closes slowly. A chosen bus that stops calling back counts as silent, because Wwise appears to skip the callbacks of a bus with nothing playing (in the T21 probe, 5 of the 16 accepted buses never called back); a master that stops, or chosen buses that never meter at all, give the plain gated mix. With `ui_ticks` (on by default, drive = buses only) the probe also registers the `UI` bus, and the sender's game source (`core/src/ui_ticks.cpp`) watches its peak once per fill: a frame over `ui_tick_threshold` and `ui_tick_rise_db` above the bus's own 500 ms average, at least 60 ms after the last tick and once the level has dropped since it, plays a 12 ms half-sine burst at 200 Hz (`ui_tick_gain`). The tick is added after the mixer, so the pause fade (the Lua mod's `haptics pause` in menus and cutscenes) does not silence it; the effects switch, the game's vibration setting and `XInputEnable` do. Every number is a `[haptics]` key; `core/include/ow2ds/haptics_tuning.h` and `bus_drive.h` give the source of each default. There is no DLL-side detection of menus: without game knowledge, nothing separates a menu from play reliably, so menus are silenced by the Lua mod's `haptics pause`, and when it is not running, by the gate (menu music is steady or beat-locked).

**Actuation.** The game fires when the analog trigger passes its own small threshold, well before the click of a Weapon effect, so the shot and the click disagree. `Device` therefore keeps two views of the pad: `raw_state()` as read, and `state()`, what the game is shown, where each trigger goes through `Actuation` (`core/src/actuation.cpp`) with the effect last applied to that side. It reports 0 until the break and the pressed value from there, so the shot coincides with the click and the press does not chatter. Vibration effects, Off and no effect pass the raw value through.

*Trigger status.* Each input report carries, at offsets 41 (R2) and 42 (L2) of the common block (USB report byte 42 and 43, Bluetooth 43 and 44), a byte per trigger: high nibble the effect status, low nibble the zone (0-9) the trigger motor is in, which rests at the effect's start zone and follows the trigger; 0x09 with no effect. Byte 47 names the active effect kinds (R2 low nibble, L2 high; 0 none, 1 feedback, 2 weapon, 3 vibration). A Weapon effect reports status 0 before its zone, 1 inside it and 2 once snapped, and holds 2 until the trigger is let back out past the start; Feedback reports 1 under load. Two independent sources agree on the offsets: DualSense-Windows reads 0x29 and 0x2A of the same block, and the openpuck project measured the layout and values on a real pad over USB (`docs/research/triggers.md`, "Trigger status"). SDL's `SDL_hidapi_ps5.c` and Linux's `hid-playstation.c` do not define these bytes. The parser keeps them in `ControllerState`; the game never sees them.

*Method.* With `[triggers] actuation = status` a Weapon effect presses when the status nibble is 2 and releases at 0; Feedback, Slope and multi-position feedback press when the zone nibble reaches the first resisting zone plus `status_zones` and release when it falls back, provided the raw value has also moved back a few units, so a flicker at a zone edge cannot chatter. The raw mapping (`raw = zone_offset + zone * zone_width`, default the openpuck fit 36z-25) is the fallback for a report whose byte is the idle value, and for an effect whose byte stays 0 through 250 reports of pulling. A raw value at or above `max_press_point` always presses, whatever the pad says, so a full pull fires with any effect and any status; that press releases only 20 units lower. The status is read in the same report as the raw value, so a fast pull presses on the first report in which the status says snapped or the raw value reaches the safe maximum; the sources give no delay between the trigger moving and the status following, and the openpuck notes only that the zone steps back about one zone per 10 ms on release. While the trigger program (`docs/trigger-feel.md`) has a kick, a cue or Off on the trigger instead of the click, the status byte describes that effect, so the actuation keeps judging by the click and uses its raw mapping for those reports: a trigger the game sees as down stays down through a kick until the raw value falls below the click's start zone. When the effect changes mid-pull a trigger the game already sees as down stays down unless the new rule calls for a release, and a trigger the game sees as up is not shown a fresh press by an effect going away (a reload with the finger down) until the finger has lifted. It runs on the worker thread; the packet number moves only when the game-facing state does. Nothing sent to the controller changes. `ow2ds.log` records the method and the fallback points per effect change, and per effect the raw range of each status and zone, which is the measured mapping.

**Audio haptics.** In audio mode the state report clears the two emulated-rumble flags (valid_flag0 bits 0 and 1) so the actuators play the stream, and the game's `XInputSetState` levels reach the actuators through the rumble synthesizer instead of the motor bytes. If capture cannot start the stream carries rumble only; if the stream itself fails (ten Bluetooth 0x32 writes refused in a row, or the USB endpoint lost or absent), that connection falls back to classic rumble. The Bluetooth 0x32 format is community-documented (SAxense, DualSenseY-v2), not Sony's. Confirmed on the owner's DualSense over Bluetooth (2026-12-11, `ow2ds_tool haptics-test`): about 497 reports in the 5.3 s run, no write failures, left, right and both felt distinctly and the sweep smooth. That confirms the layout as sent (sequence nibble 0, counter at byte 10) and the 10.667 ms pacing. Process loopback of the game's own process also works there.

**Shot kick.** With `[haptics] shot_kick` (on by default since T43, with the values the IC played: gain 0.8, floor 0.6, sound and game rumble silenced for 200 ms after the kicks; `core/src/shot_kick.cpp`) the player's own shot is felt from the fire trigger, not from the sound or the game's rumble, which arrive later. Each worker tick reads R2's trigger program: a new edge into Firing (the press the game is shown, at the click of the break) or out of it starts a train of kicks for the weapon's `triggerfeel` mode: semi-automatic one at the press, automatic one per round at the line's interval until the release (at most 5 s), burst its rounds, charge and burst-charge at the release, melee none. Each kick is a decaying sine (1 ms attack, the line's amplitude 1-8 times `shot_kick_gain`/8, lifted by `shot_kick_floor` to gain x (floor + (1 - floor) x amplitude/8), its frequency raised to at least `shot_kick_min_hz`, and its length; the program's 5, 40 Hz, 35 ms without a feel table; at most 80% of the round interval). The decay starts at once, so a slow kick peaks well under its amplitude: 40 Hz over 35 ms peaks at about 0.6 of it, at the first crest. The worker's `ShotTracker` turns the program's edge counters into trains (edges counted before it first looked never kick) and publishes them through a sequence lock (`ShotTrainBox`); the sender's `ShotPlayer` plays a new train from its first kick in the next report, waits for a kick still playing before taking the next train, so no kick is cut, and adds it in the rumble slot. While the kicks play and for `shot_kick_duck_ms` (200) after, the sound is ducked by `shot_kick_duck_db` (60, silence; 9 before T43, the rumble ducker's depth) with the ducker's attack and release, the deeper of this and the rumble duck winning, so the same shot's sound does not kick a second time. `shot_kick_rumble_duck_db` (60; 0 is off) also lowers the game's own rumble in that window, for a game that rumbles for the player's shot after the kick; the sound's ceiling keeps it at most 0.5, so a late peak higher than that is the game's rumble, which the sound duck does not touch. Every `shot_kick` key is live: the worker hands the tuning to the tracker each tick and the depths travel in the train, so a change takes effect from the next shot. The mix itself is `GameMix` (`core/src/game_mix.cpp`), which the sender and `ow2ds_tool shot-kick` share and the host tests run; `shot-kick` plays a made-up late sound (and rumble, if asked) after each kick through it, so the kick can be tuned with no game. Nothing kicks while the pipe pauses the haptics or with effects or the game's vibration off (the sender silences a kick at once, the worker stops the train), or under an Off base (empty, reloading, rechambering, holstered, dead, loading: the program never fires there). The DLL cannot see whether the game fired: a press the game ignores (sprinting, a menu, a semi-automatic pressed faster than it cycles, the last round already gone before the Lua mod's 250 ms poll sends Off) still kicks, and an automatic's kicks follow the read `ShotTime`, not the rounds, drifting a little each round.

**Latency.** Every status interval the log writes `latency ms (mean/max, count)` for the stages the DLL can time, on one clock (QPC): `capture` from the audio engine recording a packet to our read, `ring` the frames waiting when the sender reads, `bus levels` the age of the bus levels when the capture applies them, `rumble request to report` from the game's `XInputSetState` to the first report carrying the change, `fire press to report` from the input report with the press to the report carrying its kick. The rest, from the code:

| Path | Stages | Fixed by the code |
|---|---|---|
| sound (loopback) | the game's own mixing and output buffers (before the DLL; the speakers get it at the same time) -> capture read (event every engine period, about 10 ms) -> filters (high-pass 25 Hz and the 150 Hz 4th-order low-pass: a few ms of group delay at 50-100 Hz) -> onset gate (1 ms attacks) -> ring -> next report | the ring holds up to twice `ring_ms` (64 ms) and is trimmed back to `ring_ms` (32 ms); after an underrun the sender waits for two thirds of it (21 ms), at least one report |
| bus levels | Wwise meters a frame as it mixes it, before the sound reaches the capture; the gain opens in 2 ms | the felt timing is the sound's; the levels only gate it |
| game rumble | the game's frame and its own force-feedback curves (before the DLL) -> the next worker tick (at most a 4 ms read wait) -> the next report (at most 10.7 ms) -> the synthesizer's 10 ms slew to full level | |
| shot kick | the pad's input report (USB 250 a second; Bluetooth rate not measured here) -> the next worker tick -> the next report (at most 10.7 ms); 1 ms attack | |
| all | Bluetooth: one 0x32 report every 10.7 ms, written as it is filled; USB: the pad's endpoint keeps a 30 ms buffer (`kUsbBufferHns`) full, so sound reaches the actuators up to 30 ms after it is written | the pad's own playback buffering is not measurable from the DLL |

**Rumble carriers.** The heavy and light motors are synthesized at 70 and 180 Hz (`rumble_low_hz`, `rumble_high_hz`). Sources disagree: 34-50 and 85-110 Hz, 80 and 200, 60 and 180, 100 and 230 (research section 4 and 7.1), and none measured which pair feels like a DualShock 4. The research's own starting pair is 45 and 100 (section 6.3). We kept ours until there is evidence.

**Ring target.** The capture adds about 30 frames every 10 ms and the Bluetooth sender takes 32 every 10.67 ms: the same 3 kHz, so the backlog stays where priming left it, moved only by the drift between the audio clock and the performance counter until a trim or an underrun resets it. In the T21 launch it sat at 34 ms (max 40), which reads as the trim's 32 ms target with the audio clock a little fast (a guess: the drift's direction was not measured). The ring wait is measured as the sender reads, before it takes its 32 frames, so it must stay over one report (10.7 ms) plus the capture's jitter, or the read runs dry: a dropout the length of the re-prime, counted as `underruns` on the status line. The capture's own age varied 9.9 ms mean to 14.8 ms max, about 5 ms of jitter, and a packet arrives every 10 ms, so the wait swings by about 15 ms between packets. 21 ms (`ring_ms = 21`, keep 64 frames) leaves one report plus about 10 ms for that swing, and is the smallest target we would call safe on Bluetooth; 16 ms leaves about 5 ms, which the measured jitter alone uses up. If the audio clock runs slow instead, the ring drains whatever the target and re-primes now and then. `ring_ms` stays 32 until a run with a lower one shows no more underruns with signal than now; it moves the shot's late sound, not the kick, so the kick rehearsal cannot show it.

**The game's Wwise.** The executable exports Wwise 2021.1's sound-engine API by decorated C++ name, so `GetProcAddress` on the game's module reaches it with no scanning or hooks (`win/wwise_api.h`). The declarations we use are written from the public 2021.1.5 SDK headers and checked against those manglings. The probe trusts the engine only after checks: every export it calls found, `IsInitialized`, `GetAudioSettings` and `GetSampleRate` sane and agreeing, `GetIDFromString` matching our FNV-1 on every name, and in each callback the metering flags we asked for coming back and the `IAkMetering` vtable lying inside the executable. Any failure turns it off and says why. Under MSVC every engine call and the callback sit behind `__try`/`__except`. mingw-w64's GCC has no SEH, so a mingw build logs the exports and stops there: it registers nothing. The weak point left is `IAkMetering`'s vtable: no export gives the SDK version, so a Wwise that reorders it would pass every check, and only the SEH guard stands between that and a fault.

## Rules for the DLL

- It runs inside the game process. No exported function may throw, crash or wait on the device. The one exception is start-up: the first XInput call waits, at most 200 ms and on an event rather than on device I/O, for the worker's first discovery attempt, so the game's first answer already shows a pad that is present.
- When the DualSense attaches or detaches, the worker posts `WM_DEVICECHANGE` (`DBT_DEVNODES_CHANGED`) to the process's top-level windows, repeating for up to ten seconds until the game asks again. Unreal refreshes controller connection state on demand rather than every frame (its `XInput.ForceControllerStateUpdate` console variable exists to force the latter), so a pad that arrives after the engine last looked can stay invisible without this.
- `DllMain` records the module handle on load and starts nothing; start-up happens on the first XInput call. The one exception is process exit, where it makes a single bounded write on the already-open handle to release the triggers and stop rumble, so the pad is not left stiff.
- All device I/O happens on the mod's own thread. XInput calls only read the latest state and record requests.
- With no DualSense connected, the DLL is a transparent pass-through to the system XInput.
- On unload or controller disconnect, triggers are released and rumble stopped.
