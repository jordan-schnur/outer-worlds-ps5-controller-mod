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
  xinput_map       ControllerState -> XInput gamepad; XInput vibration -> rumble bytes
  config           ow2ds.ini
  command          one pipe line -> a Command
  lightbar         Solid, TwoStateCycle and Rainbow light bar animation over time
  device           one controller: reads reports, holds the latest ControllerState, sends OutputState changes
win/    Windows only, thin
  hid_transport    find, open, read and write the DualSense
  proxy            the XInput exports and the forwarders to the system DLL
  pipe_server      \\.\pipe\ow2ds
lua/OW2DualSense/  UE4SS Lua mod
```

Shared types are `ControllerState` (`ow2ds/controller_state.h`) and `OutputState` (`ow2ds/output_state.h`).

## The pipe protocol

The DLL serves the named pipe `\\.\pipe\ow2ds`. A client writes ASCII lines ending in `\n`. Traffic is one-way, client to DLL. Tokens are separated by single spaces. Numbers are decimal. A line the DLL cannot parse is logged and ignored; it never changes state and never fails the connection. When the client disconnects, the DLL behaves as if it received `reset`.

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
| `lightbar solid <r> <g> <b>` | 0-255 each. |
| `lightbar cycle <r1> <g1> <b1> <r2> <g2> <b2> <seconds>` | Fades between two colours; one full cycle takes `seconds` (decimal, greater than 0). |
| `lightbar rainbow <seconds>` | Hue cycle. |
| `lightbar reset` | Back to the configured default colour. |
| `playerleds <mask>` | 0-31. |
| `micled <off|on|pulse>` | |
| `reset` | Both triggers off, light bar reset. |

`<side>` is `left`, `right` or `both`.

The trigger effects are the six Sony effects (Feedback, Weapon, Vibration, SlopeFeedback, MultiplePositionFeedback, MultiplePositionVibration). They match the game's `EAdaptiveTriggerProfileType` one for one, so the Lua mod forwards the game's own numbers unchanged. An out-of-range argument makes the whole line invalid.

## Rules for the DLL

- It runs inside the game process. No exported function may throw, crash or wait on the device. The one exception is start-up: the first XInput call waits, at most 200 ms and on an event rather than on device I/O, for the worker's first discovery attempt, so the game's first answer already shows a pad that is present.
- When the DualSense attaches or detaches, the worker posts `WM_DEVICECHANGE` (`DBT_DEVNODES_CHANGED`) to the process's top-level windows, repeating for up to ten seconds until the game asks again. Unreal refreshes controller connection state on demand rather than every frame (its `XInput.ForceControllerStateUpdate` console variable exists to force the latter), so a pad that arrives after the engine last looked can stay invisible without this.
- `DllMain` records the module handle on load and starts nothing; start-up happens on the first XInput call. The one exception is process exit, where it makes a single bounded write on the already-open handle to release the triggers and stop rumble, so the pad is not left stiff.
- All device I/O happens on the mod's own thread. XInput calls only read the latest state and record requests.
- With no DualSense connected, the DLL is a transparent pass-through to the system XInput.
- On unload or controller disconnect, triggers are released and rumble stopped.
