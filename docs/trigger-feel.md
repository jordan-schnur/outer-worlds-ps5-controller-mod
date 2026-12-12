# Trigger feel: making weapons feel different by how they fire

Status: built, not yet felt on a pad (2026-12-12). Off by default (`trigger_feel = false` in the Lua mod's `config.lua`) until the break point is confirmed in play. Every number is a named constant in `core/include/ow2ds/trigger_feel_tuning.h`.

## Why

The game's PS5 data gives every gun the same right-trigger effect, a Weapon click at zones 4 to 6, strength 4. The behaviour that told the guns apart on PS5 lived in code that the PC build does not have: Obsidian describes the first game's PS5 version as automatics pulsing once per round, single-shot weapons squeezing then releasing, and flamethrowers giving linear pressure (`research/triggers-craft.md` 0.1 item 5, [GP8]). The profiles' unused vibration values (position 4, amplitude 5, frequency 40) fit that. So the rifle and the SMG feel the same on PC. This adds the dynamic part back, in the DLL, because only the DLL sees each input report (250 a second over USB) while the Lua mod polls every 250 ms.

## The model

One **trigger program** per trigger (`core/include/ow2ds/trigger_program.h`). It holds:

- the **base effect**: what the game's profile says, from the `trigger` line, already scaled by `[triggers] strength_scale`;
- the **firing description**: from the new `triggerfeel` line (mode, shot interval, burst count, charge time);
- a **phase**, moved by the actuation's press and release edges (the press the game sees, `core/src/actuation.cpp`) and by the clock.

It answers two questions at any moment: which effect is on the trigger now (`output(now)`), and which effect the actuation should judge presses by (`armed()`). The device sends `output(now)`; the actuation keeps using the armed effect, and is told to trust the pad's status byte only while the output is the armed effect itself. While a kick or the slack state is on the trigger, the status byte describes that effect, not the click, so the actuation falls back to its raw rule for the armed effect: a trigger that is down stays down until the raw value drops below the click's start zone. That is what "pressed" means during a Vibration: held, released by the same rule as before.

Phases:

| Phase | On the trigger | Leaves when |
|---|---|---|
| Idle | the base effect | no `triggerfeel`, melee, or the base is Off (empty, reload, holster, pause, dead, loading: the Lua mod sends Off and the program yields at once) |
| Armed | the armed effect (the base, or a lighter base for automatics) | the game is shown a press: Firing |
| Firing | the mode's schedule, timed from the press | the game is shown a release: Armed, or Released for charge modes |
| Released | the release cue (charge modes), then the armed effect | the cue ends, or a new press |
| Waiting | Off | the game is shown a release, then Armed. Entered when the base or the firing description changes while the trigger is down (a weapon swap or a reload ending with the finger held) |

Every program-added effect is bounded by the clock: `output(now)` is a pure function of the phase, the times it recorded and `now`, so a kick ends on time even if no input report arrives, and nothing can be left buzzing. A change of base, a `triggerfeel ... off`, `reset` or a pipe disconnect returns the base at once. Without a `triggerfeel` line the device does exactly what it did before (tested).

**Slack** means Off, not the base. A Weapon effect is already slack after its snap until the trigger returns below its start (`research/triggers-craft.md` 0 item 5), but whether re-sending the Weapon while the finger is past the end brings the wall back is unmeasured (section 5, test B). After a kick, Off is the only effect certain not to push on the finger; the base comes back on release, below its start zone, where it re-arms anyway.

## Per fire mode

Units: zones 0 to 9, strengths and amplitudes 1 to 8, frequency in Hz. "Res." points to `docs/research/triggers-craft.md` unless it says `triggers.md`. **Ours** marks our judgement.

| Mode | Armed (the break) | Firing, while held past the break | After release | Evidence |
|---|---|---|---|---|
| SemiAutomatic | the base Weapon (4, 6, 4) unchanged | nothing added: the Weapon's own snap and slack | the Weapon re-arms below its start | Obsidian: single-shot "squeeze then release" [GP8]; R1 (triggers.md 5). No kick by default, see below |
| Automatic, interval of 100 ms or more | the base Weapon at half strength, never below 1 (4 becomes 2) | one kick per round from the press: Vibration at the base start zone, amplitude 5, 40 Hz, 35 ms, Off between kicks, at the weapon's own interval | Armed | light break: T5, R2, fatigue 4.11 (factor 0.5 ours); per-round pulse: [GP8], 4.4, 7.3; 35 ms: 4.3 (30 ms to feel a buzz [CR12]); amplitude and frequency: the profiles' unused values (7.1); start zone at least 1 (1.5) |
| Automatic, interval under 100 ms (above 10 rounds a second) | as above | one continuous Vibration: amplitude 3, 30 Hz | Armed | no source for the pulse-to-buzz point; 4.4 recommends switching about 10 a second (weak); 7.3 row 3 for amplitude and frequency. Threshold flagged for tuning by feel |
| Burst | the base Weapon unchanged | one kick per round of the burst, from the press, at the burst interval (35 ms each, as automatic; continuous buzz for the burst if the interval is under 60 ms); then Off | Armed | R6 one break per burst (triggers.md 5); kicks per round 7.3 (weak); the 60 ms floor is the write rate, below |
| Charge | the base Weapon unchanged | Feedback from the base end zone, strength rising from 1 to 4 over the charge time; at full charge a 50 ms Vibration cue (amplitude 6, 60 Hz), then Feedback 4 holds | a 50 ms release cue, Vibration from zone 1, amplitude 6, 40 Hz | T7, R4, 4.5 (ramp, ready cue, release); cap 4 for held resistance 7.2; cue amplitude 6 not 8: T12 cap (ours); 60 Hz to make the ready cue differ in kind (4.9, ours). No charge time: a 1 s ramp and no ready cue (flagged; a cue at a guessed time would lie) |
| BurstCharge | as Charge | as Charge | one kick per round of the burst from the release, from zone 1 | R5 (weak, no shipped precedent) |
| Melee | the base Feedback (4, 2) unchanged | nothing | nothing | T9 asks for a swing-length cue, but the DLL has no swing or hit signal and 7.3 adds a hit cue only if the game exposes one. The game's light Feedback already holds no strong resistance |
| Empty, reloading, holstered, dead, loading | Off | Off | Off | T1 to T3: the Lua mod sends Off for these; the program yields to Off at once and resets |

**Every mode:** a program-added effect stops after 5 s of continuous firing (the trigger goes Off until released), so a held automatic or a held charge cannot buzz or resist for a whole fight. Fatigue complaints cluster on sustained fire (4.11, principle 6); the length is ours. Kick and buzz amplitudes are capped at 6 and held resistance at strength 4 (T12, 7.2), then scaled by `strength_scale`, never rounded to 0 (4.13). The base effect is the game's own data and is not capped (guide section 4: trust the game for which effect and where).

**Why no semi-auto kick.** The research gives native single-shot walls followed by short bursts (11 to 51 ms, 4.3) but Obsidian's own description of its single-shot weapons is squeeze then release, with the pulse reserved for automatics [GP8], and keeping families few and legible is principle 7 and R18. A kick on every semi-auto shot would make a pistol feel like a one-round SMG, which is the opposite of what the IC asked for. `kSemiKickMs` is 0; set it to 35 to try one.

## How per-shot timing fits the write rate

The device writes at most one output report every 16.7 ms (60 a second) and only when the output changed. The program does not send anything: it computes `output(now)` from timestamps, and each write samples it. So:

- A kick is one change on and one change off: 2 writes. At the fastest pulsed rate (one round every 100 ms) that is 20 writes a second, a third of the budget. Continuous buzz is 2 writes per trigger pull.
- A kick must last at least two write intervals (33.3 ms) to be written at all and to be felt for about its length; 35 ms clears that, and a static assertion keeps it so. Each kick starts within one interval (0 to 17 ms) of its scheduled time and lasts 33 to 50 ms.
- Separate pulses need a kick plus at least one interval of Off: 35 + 17 = 52 ms. Below 60 ms (the `kMinPulseIntervalMs` for bursts) a burst becomes one continuous buzz. The automatic switch at 100 ms is a feel threshold, not a write limit.
- Kicks are scheduled from the press the game is shown, at the weapon's interval, not from the game's shots, which the DLL cannot see. Over a long burst the two can drift apart by a few milliseconds a round; the 5 s limit bounds that.

## What the Lua mod reads

From the weapon's `PrimaryMode` (already read), when it is a `UFireMode` and the flag is on, through the same reflection-checked, breadcrumbed `game.read`: `ShotTime` (float), `ShotsPerBurst` (uint8), `BurstDuration` (float) and `ChargeDuration` (float). All four are in `Arkansas.hpp` `UFireMode` and the run 5 object dump. Times are taken as seconds (unverified; values outside 0 to 5 s count as unknown). `BurstShotTimes` is a `TArray<float>`; how UE4SS exposes it is untested, so it is not read, and the burst interval is `BurstDuration / ShotsPerBurst`, else `ShotTime`. Weapon mods may change the effective times (the game has a per-mod container for burst times); the base values are what we read.

## Gaps only a pad and the IC can settle

- Whether the kick feels like a pulse per round or a rattle, and the rate where pulses fuse (research section 5, test E). The 100 ms switch is the research's weak recommendation.
- Whether a Vibration from zone 1 is felt as a release cue while the finger lets go, and whether it buzzes at rest (sources conflict, 1.5).
- Whether Feedback from zone 6 under a finger already past it feels like a ramp or pushes the finger back. The actuation keeps the trigger down until it falls below zone 4, so a push cannot fire a charge weapon early unless it moves the finger more than two zones.
- How the game fires charge and burst-charge weapons (on release, or on full charge), and whether a held burst weapon fires again after `PostBurstDelay`. The program assumes fire on release and one burst per pull.
- Whether `ShotTime` is the time between rounds in seconds.
