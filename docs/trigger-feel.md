# Trigger feel: making weapons feel different by how they fire

Status: built and played (2026-12-12, three launches without a fault). On by default since T43 (`trigger_feel = true` in the Lua mod's `config.lua`); the DLL's shot kick fires from its fire mode.

Three parts, and only one knows the game:

| Part | Where | Knows the game? | Does |
|---|---|---|---|
| Trigger program | `core/` (`trigger_program.h`, constants in `trigger_feel_tuning.h`) | no | plays a firing shape (semi, auto, burst, charge, burst-charge, melee) against the press, at a given interval, with given kick and break numbers |
| Feel formula | `tools/trigger-feel.py`, constants in `tools/trigger-feel-params.json` | no (the params file's `game` section does) | turns a stats table into per-weapon numbers, the same way every run |
| Game pack | the Lua mod, `tools/weapon-stats.py` and its field map, the params file's `game` section | yes | reads the equipped weapon and its fire mode, looks the weapon up in the generated table, sends the `triggerfeel` line |

The formula lives in one place, the script. The DLL never computes per-weapon numbers; it plays the numbers it is sent and bounds them. Why this split and not the other (the DLL holds the formula and the script only normalises stats): the formula's constants are the part the IC will tune, and tuning a JSON file and rerunning a script needs no rebuild of the DLL and no game; a formula in the DLL would still need the script to normalise stats against the game's range, so the formula's inputs would be defined in two places; and a DLL with no game names can ship unchanged under a second game.

## Why

The game's PS5 data gives every gun the same right-trigger effect, a Weapon click at zones 4 to 6, strength 4. The behaviour that told the guns apart on PS5 lived in code that the PC build does not have: Obsidian describes the first game's PS5 version as automatics pulsing once per round, single-shot weapons squeezing then releasing, and flamethrowers giving linear pressure (`research/triggers-craft.md` 0.1 item 5, [GP8]). The profiles' unused vibration values (position 4, amplitude 5, frequency 40) fit that. So the rifle and the SMG feel the same on PC. This adds the dynamic part back, in the DLL, because only the DLL sees each input report (250 a second over USB) while the Lua mod polls every 250 ms.

## The model

One **trigger program** per trigger (`core/include/ow2ds/trigger_program.h`). It holds:

- the **base effect**: what the game's profile says, from the `trigger` line, already scaled by `[triggers] strength_scale` and by `resistance_scale` or `vibration_scale` for its kind;
- the **firing description**: from the `triggerfeel` line: the shape, shot interval, burst count, charge time and, when a feel table supplied them, the weapon's kick amplitude, frequency and length and its break strength and zones;
- a **phase**, moved by the actuation's press and release edges (the press the game sees, `core/src/actuation.cpp`) and by the clock.

It answers two questions at any moment: which effect is on the trigger now (`output(now)`), and which effect the actuation should judge presses by (`armed()`). The device sends `output(now)`; the actuation keeps using the armed effect, and is told to trust the pad's status byte only once the output has been the armed effect itself for two write intervals (`kStatusSettleMs`, 34 ms): until then the pad may still report the kick or the Off it was last given. While a kick or the slack state is on the trigger, the status byte describes that effect, not the click, so the actuation falls back to its raw rule for the armed effect: a trigger that is down stays down until the raw value drops below the click's start zone. That is what "pressed" means during a Vibration: held, released by the same rule as before.

Phases:

| Phase | On the trigger | Leaves when |
|---|---|---|
| Idle | the base effect | no `triggerfeel`, melee with no per-weapon strength, or the base is Off (empty, reload, holster, pause, dead, loading: the Lua mod sends Off and the program yields at once) |
| Armed | the armed effect: the base with the weapon's break (strength and zones) when given; else the base, lightened for automatics | the game is shown a press: Firing |
| Firing | the mode's schedule, timed from the press | the game is shown a release: Armed, or Released for charge modes |
| Released | the release cue (charge modes), then the armed effect | the cue ends, or a new press |
| Waiting | Off | the game is shown a release, then Armed. Entered when the base or the firing description changes while the game is shown the trigger down (a weapon swap with the finger held). A reload ending with the finger held lands in Armed, not here, because the game was shown a release while the trigger was Off |

Every program-added effect is bounded by the clock: `output(now)` is a pure function of the phase, the times it recorded and `now`, so a kick ends on time even if no input report arrives, and nothing can be left buzzing. A change of base, a `triggerfeel ... off`, `reset` or a pipe disconnect returns the base at once. Without a `triggerfeel` line the device does exactly what it did before (tested).

**Slack** means Off, not the base. A Weapon effect is already slack after its snap until the trigger returns below its start (`research/triggers-craft.md` 0 item 5), but whether re-sending the Weapon while the finger is past the end brings the wall back is unmeasured (section 5, test B). After a kick, Off is the only effect certain not to push on the finger; the base comes back on release, below its start zone, where it re-arms anyway.

## Per fire mode

Units: zones 0 to 9, strengths and amplitudes 1 to 8, frequency in Hz. "Res." points to `docs/research/triggers-craft.md` unless it says `triggers.md`. **Ours** marks our judgement.

| Mode | Armed (the break) | Firing, while held past the break | After release | Evidence |
|---|---|---|---|---|
| SemiAutomatic | the base Weapon (4, 6, 4) unchanged | nothing added: the Weapon's own snap and slack | the Weapon re-arms below its start | Obsidian: single-shot "squeeze then release" [GP8]; R1 (triggers.md 5). No kick by default, see below |
| Automatic, interval of 100 ms or more | the weapon's break from the feel table; with none, the base Weapon at half strength, never below 1 (4 becomes 2) | one kick per round from the press: Vibration at the base start zone, amplitude 5, 40 Hz, 35 ms, Off between kicks, at the weapon's own interval | Armed | light break: T5, R2, fatigue 4.11 (factor 0.5 ours); per-round pulse: [GP8], 4.4, 7.3; 35 ms: 4.3 (30 ms to feel a buzz [CR12]); amplitude and frequency: the profiles' unused values (7.1); start zone at least 1 (1.5) |
| Automatic, interval under 100 ms (above 10 rounds a second) | as above | one continuous Vibration at 30 Hz: amplitude 3 by default, the weapon's kick amplitude times 3/5 with a feel table | Armed | no source for the pulse-to-buzz point; 4.4 recommends switching about 10 a second (weak); 7.3 row 3 for amplitude and frequency. Threshold flagged for tuning by feel |
| Burst | the base Weapon unchanged | one kick per round of the burst, from the press, at the burst interval (35 ms each, as automatic; continuous buzz for the burst if the interval is under 60 ms); then Off | Armed | R6 one break per burst (triggers.md 5); kicks per round 7.3 (weak); the 60 ms floor is the write rate, below |
| Charge | the base Weapon unchanged | Feedback from the base end zone, strength rising from 1 to 4 over the charge time; at full charge a 50 ms Vibration cue (amplitude 6, 60 Hz), then Feedback 4 holds | a 50 ms release cue, Vibration from zone 1, amplitude 6, 40 Hz | T7, R4, 4.5 (ramp, ready cue, release); cap 4 for held resistance 7.2; cue amplitude 6 not 8: T12 cap (ours); 60 Hz to make the ready cue differ in kind (4.9, ours). No charge time: a 1 s ramp and no ready cue (flagged; a cue at a guessed time would lie) |
| BurstCharge | as Charge | as Charge | one kick per round of the burst from the release, from zone 1 | R5 (weak, no shipped precedent) |
| Melee | the base Feedback, at the weapon's strength from the feel table (capped at 4) when given | nothing | nothing | T9 asks for a swing-length cue, but the DLL has no swing or hit signal and 7.3 adds a hit cue only if the game exposes one. The game's light Feedback already holds no strong resistance |
| Empty, reloading, holstered, dead, loading | Off | Off | Off | T1 to T3: the Lua mod sends Off for these; the program yields to Off at once and resets |

**Settings.** `[triggers] feel = no` in `ow2ds.ini` withholds every `triggerfeel` line, live; the Lua mod's `trigger_feel` flag decides whether they are sent at all, and either off wins. What the program plays (kicks, cues, charge resistance, a per-weapon click) is scaled by `strength_scale` times `feel_scale` (0.1 to 1.0), not by `resistance_scale` or `vibration_scale`: the program takes one scale. `enabled = no`, `[general] effects = no` and the game's own adaptive trigger toggle (`game.adaptive_triggers`) turn the base Off, and the program yields to it.

**Beam weapons.** The spin beam family (`Class_SPCL/Spinbeam`, 5 classes including the zyranium ray) and the slow beam LMGs (`Class_LMG/LMG_Slowbeam`, 6 including the chainspark cannon) are plain automatic fire modes in the game's data, with a `ShotTime` of 0.16 s and 0.075 s, the damage tick of a beam. There is no separate continuous shape in the program, but an automatic whose interval is under 100 ms already plays one continuous buzz (the row above, `kAutoPulseMinIntervalMs`), so the Lua mod describes a beam weapon with a 50 ms interval (`feel.beam`, flag `beam_continuous`, default on, inside `trigger_feel`). The slow beams were already under 100 ms; the spin beams would have pulsed at 160 ms. No DLL change. A weapon is a beam when its class name contains `Spinbeam` or `Slowbeam`; the beam kinds the survey names (`UBeamMode`) are used by no weapon. Whether a continuous buzz reads right for a beam is for a play session; with `beam_continuous = false` they pulse as before.

**Every mode:** a program-added effect stops after 5 s of continuous firing (the trigger goes Off until released), so a held automatic or a held charge cannot buzz or resist for a whole fight. Fatigue complaints cluster on sustained fire (4.11, principle 6); the length is ours. Kick and buzz amplitudes are capped at 6 and held resistance at strength 4 (T12, 7.2), then scaled by `strength_scale`, never rounded to 0 (4.13). The base effect is the game's own data and is not capped (guide section 4: trust the game for which effect and where). The table above gives the defaults (amplitude 5, 40 Hz, 35 ms); a feel table replaces them per weapon, within the bounds below. A buzz keeps the weapon's weight: its amplitude is the weapon's kick amplitude times 3/5, at least 1.

**Why no semi-auto kick.** The research gives native single-shot walls followed by short bursts (11 to 51 ms, 4.3) but Obsidian's own description of its single-shot weapons is squeeze then release, with the pulse reserved for automatics [GP8], and keeping families few and legible is principle 7 and R18. A kick on every semi-auto shot would make a pistol feel like a one-round SMG, which is the opposite of what the IC asked for. `kSemiKickMs` is 0; set it to 35 to try one.

## How per-shot timing fits the write rate

The device writes at most one output report every 16.7 ms (60 a second) and only when the output changed. The program does not send anything: it computes `output(now)` from timestamps, and each write samples it. So:

- A kick is one change on and one change off: 2 writes. At the fastest pulsed rate (one round every 100 ms) that is 20 writes a second, a third of the budget. Continuous buzz is 2 writes per trigger pull.
- A kick must last at least two write intervals (33.3 ms) to be written at all and to be felt for about its length; 35 ms clears that, and a static assertion keeps it so. A per-weapon kick length is held to 34 ms or more, and to the interval less two writes (34 ms), so one late write cannot merge two kicks. Each kick starts within one interval (0 to 17 ms) of its scheduled time and lasts 33 to 50 ms.
- Separate pulses need a kick plus at least one interval of Off: 35 + 17 = 52 ms. Below 60 ms (the `kMinPulseIntervalMs` for bursts) a burst becomes one continuous buzz. The automatic switch at 100 ms is a feel threshold, not a write limit.
- Kicks are scheduled from the press the game is shown, at the weapon's interval, not from the game's shots, which the DLL cannot see. Over a long burst the two can drift apart by a few milliseconds a round; the 5 s limit bounds that.

## Per-weapon numbers: the formula

The IC's rule: the fire mode chooses the shape, the gun's stats set the numbers. `tools/trigger-feel.py` computes, for every weapon in a stats table, the six numbers the `triggerfeel` line carries after the timing: kick amplitude, kick frequency, kick length, break strength, break start zone, break end zone. Every constant below is in `tools/trigger-feel-params.json` (`formula`); everything marked ours is our judgement, set to meet the two anchors at the end.

**1. Inputs.** Per weapon, from the stats file (names mapped by the params file's `game.stats`; any may be missing):

| Input | Meaning | OW2 field |
|---|---|---|
| `damage_per_shot` | damage times pellets per shot (pellets 1 when absent) | `damage`, `pellets_per_shot` |
| `recoil` | how hard the recoil is (larger: harder) | `recoil_speed_multiplier` (direction is our reading, unverified) |
| `weight` | how heavy the weapon is | `weight` |
| `shot_interval` | seconds between rounds | `shot_time` |
| `melee_swing` | seconds per swing (melee only) | `melee_swing_time` |

**2. Normalise by rank, not by value.** Each input becomes its mid-rank percentile among the game's weapons that have it: `q(x) = (count below x + count equal to x / 2) / n`, 0 to 1. Guns and melee are ranked apart; weapons the player never holds (`game.exclude_flags`, NPC weapons in OW2) are left out of the ranks. Ranks need no unit, no log scale and no outlier rule (a 999-damage special weapon is just the top rank), and the median weapon is 0.5 by construction, which is what anchors the curves.

**Inferred values.** A stat whose `source` says `assumed_default` was filled by the stats extractor, not read from the game's data. It is used for its own weapon but never enters the ranks of the others. In the 2026-12-12 file the only inferred stat is `fire_mode`, filled as Automatic for 70 classes (every automatic family: AR, SMG, LMG, the beams, the Minigun, and 10 NPC classes). The fire mode decides the shape, not a rank, so those weapons' damage, recoil, weight and interval, which the assets do record, are ranked as usual. Their rows are marked (`mode_assumed = true` in the table, `*` in the summary). In game the shape comes from the live `FireMode` read; the table's mode is only a label.

**3. Two scores** (weighted means of the percentiles a weapon has; a missing input drops out and the rest are re-weighted; a weapon with none is 0.5):

- heft `H = 0.3 q(damage_per_shot) + 0.3 q(recoil) + 0.2 q(weight) + 0.2 q(shot_interval)`: how heavy the gun's action is. A slow-firing gun ranks heavier, so a light rapid gun ends up with a lighter, earlier break (the IC's brief). Ours.
- punch `P = 0.5 q(damage_per_shot) + 0.5 q(recoil)`: how hard each shot kicks back. Ours.

**4. Curves.** Each output is piecewise linear through its knots, rounded half up:

| Output | Knots (score, value) | Range | Evidence |
|---|---|---|---|
| break strength | H: (0, 2) (0.5, 4) (1, 8) | 2 to 8 | the median weapon gets the game's own 4; the top reaches the game's 8 (anchors). Light weapons stay at 2 or more so the click is still felt (T5, R2) |
| break start zone | H: (0, 3) (0.5, 4) (1, 5) | 3 to 5 | median at the game's 4; heavy single shots break later, light rapid ones earlier (IC brief); one zone either side is ours, well inside the Weapon effect's valid start of 2 to 7 (res. 8.1) |
| break end zone | start + 2 | 5 to 7 | the game's own 2-zone click |
| kick amplitude | P: (0, 2) (0.5, 4) (1, 6) | 2 to 6 | the cap 6 (T12); the low end and the curve are ours |
| kick frequency | P: (0, 60) (0.5, 45) (1, 30) | 30 to 60 Hz | no source: that a lower frequency reads as a heavier thud is ours, to be felt; the 30 and 60 ends are the buzz and the charge cue already in use, the 45 middle is near the default 40 |
| kick length | P: (0, 35) (1, 50) | 35 to 50 ms | 35 ms is the shortest felt as a pulse [CR12]; native kicks run to 51 ms (4.3) |
| melee strength | q(melee_swing): (0, 1) (0.5, 2) (1, 4) | 1 to 4 | the median melee weapon gets the game's own Feedback 2; the cap 4 for held resistance (7.2) |

Timing is not a formula: the interval is the weapon's own shot interval in ms (a burst's is its burst duration over its rounds when the duration is known), the burst count its rounds per burst, the charge time its charge duration in ms. Unknown is 0, and the DLL uses its defaults.

**5. Bounds.** After the curves and after any override, every number is clamped to what the DLL accepts and keeps safe: strength 1 to 8 (melee 1 to 4), start 2 to 7, end start + 1 to 8, amplitude 1 to 6, frequency 1 to 255, kick 34 to 100 ms, interval 0 to 10 000 ms, count 0 to 20, charge 0 to 30 000 ms. The DLL clamps again on its side (`trigger_program.cpp`), so neither a bad stat nor a bad line can go past them.

**6. Overrides.** `overrides` in the params file replaces any output for one weapon, keyed by its display-name id (`"2:4754"`), and is bounded like the rest. It ships empty.

**7. The game's own per-weapon profile wins.** When the game's data has a custom profile for the weapon (the Lua mod's profile source is `custom`), the Lua mod sends the table's kick numbers but 0 for the break (keep the base), so the designer's own break stands. In OW2 that is one weapon, the Minigun, at Weapon 4 6 8.

**Anchors, on the 2026-12-12 stats** (`.recon/data/weapon_stats.json`, 277 player weapons):

| Anchor | Wanted | Formula gives |
|---|---|---|
| a mid-range gun (AR Standard, automatic, 100 ms) | the game's 4 6 4 | 4 6 4 (H 0.46 to 0.52) |
| the game's strength-8 weapon (Minigun, automatic, 133 ms) | at or near the top | strength 6 (H 0.70), the top value among automatics; heavier single shots (launchers, pump shotguns, the BigBang) reach 7. In game its own 8 stands (rule 7) |
| melee, median | the game's Feedback 2 | light melee 2, heavy melee 3 |

**Rerunning.** After a game patch: `tools/weapon-stats.py` then `tools/trigger-feel.py build --stats weapon_stats.json -o <Scripts>/ow2ds_feel.lua` (install.md). The output is a pure function of the stats file and the params file: the same inputs give the same file byte for byte (tested). `trigger-feel.py summary` prints, per family and shape, the minimum, median and maximum of every number; `trigger-feel.py line --fire-mode Automatic --shot-interval 0.133 --damage 29 --recoil 1.5 --weight 5 --stats weapon_stats.json` places a made-up weapon among the game's and prints the `ow2ds_tool trigger-feel` command that plays it.

## Porting to another game

What you reuse unchanged:

- the DLL: the trigger program, the actuation and the `triggerfeel` protocol line (`docs/architecture.md`);
- `tools/trigger-feel.py` and the `formula` section of its params file (start from these constants; retune by feel);
- `ow2ds_tool trigger-feel` to feel any shape and numbers on the pad with no game running.

What you supply:

- a stats extractor that writes the stats file's shape: `{"weapons": [{"family", "tier", "flags": {...}, "name": {"string_table_id", "string_id"}, "stats": {name: {"value": v} or v}}]}`. For an Unreal game, `tools/weapon-stats.py` with a new field map may be all of it. The name pair is whatever id the game pack can read from the equipped weapon at run time; the table is keyed `"<table>:<string>"`;
- the params file's `game` section: which stats fields are the formula's inputs, the game's fire-mode names to the six shapes, which flags mark weapons the player never holds, and a tier order for weapons that share a name;
- the game pack's run-time side: read the equipped weapon's id and fire mode, look the weapon up in the generated table, and send `trigger` (the base) and `triggerfeel` lines, with Off on reload, holster, death and loading.

## What the Lua mod reads

From the weapon's `PrimaryMode` (already read), when it is a `UFireMode` and the flag is on, through the same reflection-checked, breadcrumbed `game.read`: `ShotTime` (float), `ShotsPerBurst` (uint8), `BurstDuration` (float) and `ChargeDuration` (float). All four are in `Arkansas.hpp` `UFireMode` and the run 5 object dump. Times are taken as seconds (unverified; values outside 0 to 5 s count as unknown). `BurstShotTimes` is a `TArray<float>`; how UE4SS exposes it is untested, so it is not read, and the burst interval is `BurstDuration / ShotsPerBurst`, else `ShotTime`. Weapon mods may change the effective times (the game has a per-mod container for burst times); the base values are what we read. A member whose read fails keeps the value last read for the same weapon, so one bad poll cannot change the line mid-pull.

The per-weapon table, `ow2ds_feel.lua` beside `config.lua`, is read once at the data stage when the flag is on, evaluated with no globals and validated (`feel.lua`); an invalid file is logged and ignored. The weapon is looked up by the display-name key the mod already reads for the game's custom profiles (`datatables.loc_key`). Live timing wins over the table's; the table fills in timing the live read could not get and adds the six numbers. A weapon not in the table, or no table, gets the timing-only line, as before.

## Gaps only a pad and the IC can settle

- Whether the kick feels like a pulse per round or a rattle, and the rate where pulses fuse (research section 5, test E). The 100 ms switch is the research's weak recommendation.
- Whether a Vibration from zone 1 is felt as a release cue while the finger lets go, and whether it buzzes at rest (sources conflict, 1.5).
- Whether Feedback from zone 6 under a finger already past it feels like a ramp or pushes the finger back. The actuation keeps the trigger down until it falls below zone 4, so a push cannot fire a charge weapon early unless it moves the finger more than two zones.
- How the game fires charge and burst-charge weapons (on release, or on full charge), and whether a held burst weapon fires again after `PostBurstDelay`. The program assumes fire on release and one burst per pull.
- Whether `ShotTime` is the time between rounds in seconds.
- Whether the per-weapon numbers make guns feel different in the right order. The weights and knots are ours; only the anchors are fixed. The likeliest to need retuning: the heft weights and the 2 to 8 strength range (8 on a semi-automatic break may be too stiff; research flags a felt cap near 6 for repeated pulls, T12).
- Whether `recoil_speed_multiplier` measures recoil strength (larger is harder). It ranks the Minigun and the Spinbeam highest and pistols lowest, which fits, but no source says what it is. Setting its weights to 0 in the params file removes it.
- Whether the game's own custom profile should win over the formula (rule 7). Undo: drop the `game_profile` argument in `game.lua`, and the Minigun gets the formula's 6.
