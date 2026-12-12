# Adaptive trigger craft: how to design and tune a DualSense trigger effect

STATUS: COMPLETE (2026-12-11, second pass finished). Sections 0 to 2 come from the first checkpoint, amended with what the later reading changed (amendments are marked "[amended]"). Sections 3 to 9 were added in this finish. All numbers are sourced or marked as my arithmetic or inference.

Research date: 2026-12-11. Companion to `docs/research/triggers.md` (first pass: what games do, what players think). This file answers: how a trigger effect is built, why it feels the way it does, and how to tune one.

## Method and its limits

- Web pages were read through a fetch tool that returns an extraction answered against my question, not raw HTML. GitHub source (mods, tools, Sony's header as redistributed by Valve) was read as raw files from local clones, so those values are exact.
- This finish: four more parallel research agents (corpus of mod values, hardware and vocabulary, design craft and measurement, gap retry) wrote notes that I read in full; I did not re-fetch their pages myself, so every fact below that comes from them is as reliable as their notes (they report which pages were extractions, snippets or stubs). The earlier checkpoint was built by six agents whose raw notes did not survive; their findings stay in sections 0 to 2 and their source IDs (H, V, G, R, K, M) are listed by family in section 9 without individual URLs.
- Fresh research for the checkpoint was split across six parallel research agents (hardware, vocabulary, game-mod corpus, racing and presets, design craft, measurement and gaps). I read all their notes and re-checked a sample against primary files myself: Sony's `isteamdualsense.h` ranges, the RDR2 `weapons.json`, the Starfield formulas, the DS5Dongle captured effect files (decoded independently, results match), the Sony patent text, and the openpuck status-byte PR.
- Source IDs: H = hardware, V = vocabulary, G = game-mod corpus, R = racing/emulator/preset corpus, K = craft, M = measurement and gaps. `FP:Sn` = a source of the first pass. Types: P primary (Sony, developer, vendor docs, patent, paper, source code of the thing itself), S secondary (press), C community. Values in community mods are community choices, never a developer's tuned values.
- No number in this file is mine except arithmetic that is labelled as such.

## 0. Headline findings

1. **Zones are not distances and strengths are not forces.** Sony's patent splits the arm's range into 10 zones (P0 to P9) over a 0 to 255 trigger value and says the mapping varies per device (raw 30 is P0 on one unit, 32 on another) [H11]. Microsoft's docs say the same and call strength relative, not calibrated [H28]. No measured newtons per strength step exists; the one number found (3.1 to 9.8 N) is from an anonymous low-reliability review [H36]. Tune by feel on hardware, in ratios.
2. **The break point must be compared with the game's firing value.** XInput's conventional trigger threshold is 30 of 255 (about 12 percent) [K-B1]. One bench measurement on a real DualSense put a Weapon effect over zones 4 to 7 at about 121 (effect begins) and about 228 (fired) of 255 [M6, single source]. Shipped PS5 breaks cluster at zones 2 to 3 [K-E3]. If a game fires at 30, the shot fires before a zone 2 to 3 wall is felt. Our proxy XInput DLL sits between controller and game, so we can hide the pull until the felt break (the technique bridges use [K-E4]). The game's real fire threshold is unmeasured and must be logged.
3. **Shipped PS5 effects are available as captured packets** (42 files, DS5 Dongle Studio, decoded by me). Pistols and shooters break early (zone 2 to 3, often strength 1 to 5, i.e. a light break, not a hard wall); "empty" is a late light wall (zones 6 to 7, strength 1); Ratchet and Clank breaks at zones 3 to 6 at strength 8 then holds zone 9 at strength 1. These are tool-captured (community), but they are the closest thing to developer values that exists. The first pass said none existed.
4. **Only Off, Feedback, Weapon, Vibration, multi-position feedback, slope and multi-position vibration are official** (Sony header, Apple, Steam). Bow, Galloping and Machine are firmware leftovers that may disappear [V1, V16].
5. **Weapon only releases.** Resistance falls to zero after the end zone and re-arms only when the trigger returns below the start. Active push-back exists only in unofficial Bow [V1, V16].
6. **One effect per trigger; no layering.** A per-shot kick is a swap: send a short Vibration, then restore the base effect [V2, V23]. Kick lengths in mods: median about 38 ms for pistols and semi-autos, about 105 ms for shotguns (n and spread in section 3).
7. **Vibration frequency is quantised.** Sony documents 0 to 255 Hz; a reverse-engineering note says the firmware divides a 1 kHz clock by an integer, so values above about 36 are coarse (251 gives 333 Hz) [V24, single source]. Mods cluster kicks at 30 to 76 and avoid values above 40 for sustained effects.
8. **Hardware gotchas that recur across independent tools:** vibration mode clicks at near-zero force, so engage it only past a small pedal threshold [R3]; a vibration that starts at zone 0 keeps running at rest [R19]; scaling must never round a non-zero strength to 0 [R19, G9]; games that set and clear an effect about 16 times a second can cut a snap, so hold a clear for about 100 ms [K-E5].
9. **Force discrimination is poor.** Weber fractions 5 to 10 percent above 0.5 N and 15 to 27 percent below [K-C4]; in a trigger-spring study 7 of 21 people were at chance for a 100 percent resistance step [K-C1, a different device]. Space strength levels widely; do not rely on fine gradations.
10. **Failure mode is the return spring, not the effect strength.** Four independent reports of a snapped or dislodged R2 spring; gear stripping rests on one repair shop; no failure rates exist [H9, H13 to H18]. Edge medium and short stops disable effects [H20].
11. **Measurement gap confirmed.** Nobody has published actuation time, latency or position-versus-time with effects on versus off [M1 to M4]. The input report exposes a status nibble and zone nibble per trigger, so a logger can measure the real break point [H27, M6].
12. **Outer Worlds 2 and Avowed PS5 per-weapon trigger behaviour remains undocumented** in any review or patch note; the Astro Bot GDC talk is members-only and unreadable [M26]. [amended: see 0.1 and section 6.]

### 0.1 What the finish added (the findings most useful to someone designing effects)

1. **Zone-to-travel: one measurement, device-dependent.** The only measurement is a fit of raw R2 about 36 x zone - 25 from two points (zones 4 and 7) on one real pad over USB [HW6, single source]; Sony's patent says the mapping varies per device [HW3]; emulators assume 25.5 counts per zone with no measurement [HW9, HW10, HW8]. No millimetre or degree figure exists anywhere. Calibrate each pad with our own logger (section 5).
2. **The snap occurs on entering the end zone** (arithmetic of mine on the same measurement: a Weapon end of 7 fired at about 228, and the line puts zone 7 at 227). For the game's Weapon 4 to 6 that predicts a wall from about raw 119 to about 191, a stroke of about 72 counts or 28 percent of travel. Unverified on our pad; section 5 test B settles it.
3. **The controller reports its own "fired" state.** Status 2 on a Weapon means the snap has happened and persists until the trigger returns below the start. That is a better hold-off signal for the mod than a raw threshold, if it holds on our unit (single-source layout, section 1.9).
4. **Shipped native PS5 effects are mild and early**: 42 captured files show the commonest gun wall at zones 2 to 3, strength 1 to 5 (DOOM The Dark Ages uses zones 2 to 3, strength 1, for four weapons). The game's start 4, end 6, strength 4 is a later and longer wall than most of those, at similar strength [DS5 Dongle Studio captures, community tool].
5. **Obsidian's own taxonomy exists** (Spacer's Choice, 2023): flamethrower gets linear pressure, automatic weapons a pulse per round, single-shot weapons squeeze then release [GP8, primary]. It matches the Outer Worlds 2 data (every gun a Weapon click) except automatics, where a per-round pulse is the studio's stated pattern and the profiles' unused vibration values (position 4, amplitude 5, frequency 40) are consistent with it (inference).
6. **Per-shot kick evidence is thin and mostly short**: native captures use 11 to 51 ms bursts (TLOU 11 to 12 ms, DOOM The Dark Ages pump action 34 ms, Spider-Man 51 ms); mods use 11 to 100 ms. A fingertip needs about 30 ms of vibration to feel a buzz rather than a tap [CR12, different actuator]. Whether to pulse per shot or buzz above roughly 10 shots a second has no source; it must be tested (section 4.4).
7. **Timing window for coincidence**: audio and touch judged simultaneous across about minus 26 to plus 51 ms in the best controlled study (finger shaker, not triggers), with audio-first the less tolerated direction [CR7, CR8]. Working target for trigger break versus gunshot sound: within about 30 ms, which is my inference.
8. **Restraint and an off switch are the consistent human-factors messages**: reserve the strongest effects for rare moments (Housemarque, Meta) [CR1, CR37]; AbleGamers asked for an off switch and Sony ships intensity as an accessibility control [CR34, GP24]. There is no measured fatigue data for adaptive triggers; complaints cluster on sustained multiplayer fire.
9. **No latency or actuation data with effects on versus off exists**; we have to measure it (section 5).


## 1. Hardware and physics

### 1.1 Mechanism

| Fact | Evidence | Type | Notes |
|---|---|---|---|
| Each trigger has its own motor driving a worm or spiral gear that moves a lever (arm) in the trigger's path. Unpowered, it is a plain spring trigger. | [H1], [H2], [H3], [M32] | S, three consistent teardowns | The motor can add resistance and also push back actively (Hackaday). |
| Motor type: "two DC rotary motors". | [H21] | S | Another blog says brushless, unsourced [H35]. Treat as DC. |
| The arm position is stepped and reported to the host (`armPosition`, 0 to 1, "not the same as the trigger's value"). | [H30] | P (Apple) | Confirms arm and finger are separate quantities. |
| Standard trigger position sensing: graphite pad. Edge: Hall effect sensor. | [H8] | P/S | Potentiometer versus encoder for the arm: unresolved, search snippets only. |
| The first prototype used two high-powered Maxon motors with excellent clicks; cost forced a cheaper motor plus unnamed "perceptual tricks". | [M30], inventor interview, 1 source | S | Inference: crisp breaks are partly a perceptual trick and may not scale linearly. |
| Each trigger module is replaceable (screws, ribbon cable). | [H4], [H6], [H7] | P/S | |

### 1.2 What a zone is

- 10 control zones P0 to P9 over the arm's range; trigger depression is 0 to 255 [H11]. Mapping to raw values is device-specific; patent example 30 versus 32 for the P0 boundary.
- Legacy raw start positions (modes 0x01 and 0x02) run 0 to 238; trigger input 0 to 255 corresponds to start values about 30 to 172 (0x01) or 30 to 167 (0x02); mode 0x06 region 26 to 168. Single source, early firmware, author without a PS5 [H23].
- Bench points on a real controller over USB: Weapon over zones 4 to 7 reported "in effect" from about analog 121 (bench range 119 to 123) and "fired" from about 228 (227 to 233) [M6, single source]. Arithmetic of mine: that is about 27 counts per zone, and zone 4 starts at about 47 percent of the 0 to 255 range. One reverse-engineering note says about 32 counts per zone with the top zones barely reachable [V24]. The two disagree; calibrate per controller (JoyShockMapper ships a per-trigger offset and range calibration, example offsets 20 and 31, ranges 167 and 175 [V20]).
- Consequence for design (inference): zones 8 and 9 sit near or beyond the useful end of travel. A Weapon end of 8 releases late; Sony's own limits (start 2 to 7, end up to 8) reflect this.
- No millimetre or degree figure exists in any source, including both patents.

### 1.3 Strength and amplitude

- 8 levels, stored as value minus 1 in 3 bits; 0 means Off [V1, V16]. Microsoft: relative, not calibrated force; "start with low levels" [H28].
- Force: no load-cell or gauge measurement of the DualSense trigger found. The only figure (3.1 N at rest, 9.8 N peak, claimed IMADA gauge) is from an anonymous review whose own numbers are internally inconsistent [H36]. Do not cite.
- Power reduction: output byte 37 counting the report ID, byte 36 not counting it [amended: the finish confirms the offset is 36 without the ID; the block offsets in 1.8 are numbered the same way], upper nibble for the trigger. One note says 0 to 7 in 12.5 percent steps and only for auto-repeating (vibration-type) effects, not static resistance [H23]; dualsensectl masks 0 to 7 and calls it trigger vibration attenuation [H25]; a wiki struct says 0 to 0xA [H27]. Conflict on range and scope. Needs valid flag 1 bit 6 (0x40). [amended: range conflict is 0 to 7 in dualsensectl versus 0 to 0xA in DS5 Dongle Studio, which says a tester confirmed the trigger nibble on hardware; Nielk1 said he never tested it; one reverse-engineering note says it affects only vibration-type effects [HW8, HW13, HW2].] Nobody verified that this is what the PS5 Trigger Effect Intensity setting uses.

### 1.4 Speed and dynamics

- No measured arm travel time or effect-change latency exists.
- One reverse-engineering note reports that resistance engages over "about 30 steps" and that reversing the arm's last direction needs 5 to 7 increments of change before it moves [H23, single source, no timing]. Practical reading (inference): very short or very fast Feedback changes may be blunted.
- A practitioner measured HID round trip at about 30 ms (Bluetooth 7 to 30 ms assumed) and reported that switching a mode on and off opened a roughly 30 ms window where a click could be missed [K-E2, single hobbyist, internally contradictory and later retracted in part].
- Bluetooth output: about 40 reports a second, about 22 ms per write on macOS, measured by one author [G15]. A Rust tool measured about 30 ms from game to moving motor over Bluetooth on one PC [R19, single source].

### 1.5 Vibration

- [amended] Vibration at rest: a Vibration whose start is zone 0 also runs while the trigger is released, because the resting trigger counts as zone 0 [HW22]; DS5 Dongle Studio goes further and says the zone bytes do not restrict where it buzzes [HW8]. Start at zone 1 or higher and gate in software. A vibration asserted at full pull can also resonate against the body [HW8]. The firmware does not keep buzzing from one command in that tool's experience; it re-sends every 25 ms [HW8, single]. Real game packets show light vibration is normal: Spider-Man 2 on PC sends Vibration amplitude 2, frequency byte 180, all zones [HW9, user log, decode mine].
- Vibration is the same arm oscillating and striking the trigger ("trigger arm will continue to strike against the trigger", [V1]; Apple says the same [H30]; the patent says the arm vibrates [H10]).
- Frequency byte: Sony header says 0 to 255 Hz [V16]. A reverse-engineering note says a fixed 1 kHz clock with an integer divisor, so the byte is a true Hz value only up to about 36 and coarse above (step list 38, 39, 41, 42, 44, 46, 48, 51, 53, 56, 59, 63, 67, 72, 77, 84, 91, 101, 112, 126, 143, 167, 201, 251; 251 gives 333 Hz, 201 gives 250 Hz) [H23, V24, single source, not checked on hardware].
- Useful band: mods use 20 to 76 for kicks; sustained effects mostly below 40; the DSX author's own guidance is 40 or less [V9, FP:S74]. Newer tools exceed it (racing tools use up to 130 to 220 for short bursts) [R1, R5, R7].
- Amplitude: 8 levels. Vibration rides on top of whatever the finger is doing; nothing resists, so a finger can ride over it.
- Noise: no measurement. Racing users report loud trigger return noise when a rapid effect is used [R22]. Heat: no measurement; the input report carries one whole-controller temperature byte [H27].

### 1.6 Failure and wear

- R2 going loose after a snap: about 9 of 50 posts on page 1 of a 17-page ResetEra thread (Dec 2020), 30 plus reporting none; two independent teardown reports and users on Push Square and iFixit found the return spring snapped or dislodged [H9, H13 to H17].
- iFixit (2023): many owners reported one of the two springs wearing out and breaking; the Edge uses a more robust spring [H8].
- A trade report says Sony changed the spring from 0.25 to 0.3 mm in 2022 (via TronicsFix, single source) [H17]; a repair shop says the mechanism never changed [H18]. Conflict, both single source.
- Gear stripping: one repair shop's unsupported claim [H18]. Link to effect strength or cadence: no evidence either way. Plausible stress (inference): spring cycles scale with pull count, so high-rate autofire pulls at any strength are the likely wear driver.
- No failure rate, no class action about triggers (the one suit found is about sticks).

### 1.7 DualSense Edge

- Stop sliders (long, medium, short stroke). At medium or short, the trigger effect function does not work [H20, FP:S61]. Mapping of zones when the stroke is shortened: not documented.
- Edge reports at 1000 Hz; standard DualSense 250 Hz over USB (SDL comment) [M9, M10].
- Bungie advice via Sony: medium R2 stop for repeated semi-auto shots [FP:S63].

### 1.8 Firmware and transport

- Output report: USB report 0x02, 63 bytes; Bluetooth 0x31, 78 bytes with CRC32 [H24]. Right trigger block is 11 bytes (mode plus 10 parameters) at common offset 10; left at 21; host timestamp 32 to 35; power reduction 36 [H23, H24, H25, H26]. Right and left update bits are valid flag 0 bit 2 (0x04) and bit 3 (0x08) [H25]. One tool names them the other way round (harmless there) [V13].
- Persistence: the arm holds the last command; no source documents what happens on disconnect. One anecdote (search summary only) says a power cycle clears a stuck heavy trigger. Microsoft's guidance: send Off for each trigger when stopping or giving up ownership [H28]. Do not use modes 0x00, 0xFC to 0xFE or the legacy Simple or Limited modes; debug modes can leave the trigger state corrupt until reset [V1].
- Wired versus wireless strength: opposite user reports, unresolved [H33]. Sony's product page says haptics and triggers may require USB [M17]. Tune over USB.
- [amended] The Bow byte-order conflict recorded earlier did not reproduce: the Nielk1 gist, dualsensectl, dualsense-ts and DualSenseY all put strength in the low three bits and snap in the next three [HW1, HW13, HW19, HW18]. Treat Bow layout as agreed, Bow as unofficial.
- No firmware release is documented as changing trigger feel. Firmware 0x0224 and later gates an improved rumble flag only (rumble, not triggers) [H26, H27].

### 1.9 Input readback

- [amended] Measured behaviour on a real pad (single source, openpuck fork PR 19 [HW6]): idle reads 0x09; with an effect set the low nibble rests at the effect's start zone and follows the finger once the finger pushes the arm; on release it steps back at about one zone per 10 ms; Weapon status 0 before the start zone, 1 in the wall, 2 after the snap until the trigger returns below the start; Bow, Galloping and Machine report no effect. Two emulators disagree with this (VIIPER keeps the nibble at 9; ApexSenseBridge sets it differently) [HW9, HW10], so they are not evidence.
- Input report (after the report ID): byte 41 R2 and byte 42 L2, high nibble status, low nibble zone 0 to 9 (idle 0x09); bytes 43 to 46 echo the host timestamp; byte 47 active effect (low nibble R2, high nibble L2; 1 feedback, 2 weapon, 3 vibration) [M6, H27, single source for layout].
- Status meanings: Feedback 0 before, 1 in effect; Weapon 0 before start, 1 in effect, 2 after end until the trigger returns below start; Vibration 0 not vibrating, 1 vibrating [V1, M5, H30].
- Trigger values are 8 bit [H24].

## 2. Effect vocabulary

Units: positions are zones 0 to 9, strengths and amplitudes 0 to 8, unless stated. "Official" means in Sony's header, Apple and Steam [V16, V17, V18].

| Effect (aliases) | Mode byte | Parameters and range | What it does physically | Feel, in the words of tool authors | Good for | Bad for | Status |
|---|---|---|---|---|---|---|---|
| Off | 0x05 | none | Arm withdrawn to neutral | plain spring | everything idle | | official |
| Feedback (Resistance, Rigid, ContinuousResistance) | 0x21 | position 0 to 9; strength 0 to 8 | Constant push-back from the position to the end of travel | steady stiffness from a set point; `feedback 0 1` slight, `feedback 5 8` strong [V6] | brakes, held draw, aim tension, heavy lever | distinct moments (a step, not a click); fatigue if held strong over long travel (inference) | official |
| Multi-position feedback (feedback-raw) | 0x21 | 10 strengths 0 to 8 | Per-zone push-back | steps, bumps, detents; "rusty" alternation; ramps | custom curves, gear notches, ratchets | cannot build Weapon's snap: a strength-0 zone is a gap, not a click, and the status nibble does not change [V6] | official |
| Slope feedback | 0x21 | start 0 to end; end start+1 to 9; start and end strength 1 to 8 | Built by filling 10 zones with interpolated strengths | ramp, harder the further you go | draw weight, brake, charge | no click; 8 levels means integer steps | official (a factory over the multi-position bytes) |
| Weapon (SemiAutomaticGun, Click, Wall, Rigid_AB) | 0x25 | start 2 to 7; end start+1 to 8; strength 0 to 8 | Wall between start and end, then force drops to zero; re-arms below start | resistance builds then snaps through; `weapon 2 3 8` strong and stops almost at once, `weapon 2 8 8` to the end of travel [V6] | semi-auto fire, pistol, shotgun break, switches | held fire (no continuous state); no wall below zone 2 | official |
| Vibration (VibrateTrigger, AutomaticGun, Rifle) | 0x26 | position 0 to 9; amplitude 0 to 8; frequency 0 to 255 (0 = Off) | Arm oscillates from the position to the end | continuous buzz; `vibration 1 8 1` "like holding a giant clock" [V6] | auto-fire texture, engines, charge, status | no resistance; buzzes all the time unless stopped; high bytes coarse | official |
| Multi-position vibration | 0x26 | frequency plus 10 amplitudes | Per-zone amplitude | grows or changes as you press | pressure-dependent buzz | Nielk1: may not perform as expected; argument order differs between tools (Sony and DualSenseY: frequency first; DSX kit: last) [V1, V10] | official (per Sony) |
| Bow | 0x22 | start 0 to 8; end start+1 to 8; strength 1 to 8; snap 1 to 8 | Weapon-like plus an active snap-back push on release | strong at start then released; `bow 1 8 8 8` strong snap back [V6] | draw and release, crossbow, a kick after the break | unofficial, may be removed; byte-3 bit order for strength versus snap conflicts between sources (untested) [V1, V22] | unofficial |
| Galloping | 0x23 | start 0 to 8; end start+1 to 9; first foot 0 to 6; second foot up to 7; frequency | Two-beat oscillation | heartbeat, horse gallop; discernible only at low frequency | charge ramp (used by Cyberpunk mod), heartbeat | narrow, unofficial | unofficial |
| Machine | 0x27 | start 0 to 8; end start+1 to 9; amplitude A 0 to 7; amplitude B 0 to 7; frequency; period (tenths of a second) | Vibration whose amplitude cycles A to B | machine-gun bursts, jackhammer; `machine 1 9 7 7 9 1` [V6] | autofire cadence | phase starts at engagement, little timing control; unofficial | unofficial |
| Legacy Simple_Feedback / Simple_Weapon / Simple_Vibration, Limited_* | 0x01, 0x02, 0x06, 0x11, 0x12 | raw 0 to 255 | older firmware variants | | | cannot fully disable; do not use | avoid |
| Debug | 0xFC to 0xFE | | calibration-like | | | corrupt state until reset | never |

### 2.1 DSX presets (reproduced by DualSenseY as raw blocks, single source, untested)

GameCube 0x02 144 160 255 (click near the end); VerySoft 0x02 128 160 255; Soft 0x21 69 160 255; Hard 0x21 32 160 255 x5; VeryHard 0x21 16 160 255 x5; Hardest 0x02 0 255 x5; Rigid 0x01 0 255; Choppy 0x21 2 39 33 39 38 2; Medium 0x22 2 35 1 6 6 1 33; VibrateTrigger 0x26 37 35 6 39 33 35 34 [V11]. DSX's author told Nielk1 that the GameCube feel cannot be reproduced with the official effects [V2]. Another tool defines presets in official terms: GameCube click = Weapon 6, 8, 6; Very soft to Rigid = Feedback position 0 strength 2 to 8; Choppy = multi-feedback 6,0,6,0,6,0,6,0,6,0; Vibrate pulse = Machine 0 9 7 1 freq 30 period 3 [R19].

### 2.2 APIs and platforms

| Platform | What it exposes | Source |
|---|---|---|
| Sony (header redistributed by Valve) | The seven official modes; 10 control points | [V16] |
| Apple GameController | Same modes with floats 0 to 1 (rounded x9, x8, x255); status and `armPosition` readback | [V18] |
| Microsoft GameInput 3.5 helper | Off, Feedback, Weapon, Vibration over USB only; effects replace, never layer | [H28, H29] |
| Steam | `SetDualSenseTriggerEffect` takes Sony's struct; no documentation of Steam Input's own feel settings | [V17] |
| SDL3 | Raw `SDL_SendGamepadEffect` only; no trigger effect API; pending same-type reports coalesce, latest wins | [V3, V4, R21] |
| Linux kernel | No trigger support | [V27] |
| Unreal Engine | Resistance (start and end position and strength), Feedback and Vibration curves; ranges undocumented; community plugin documents 10 effects | [FP:S65 to S67], [V22] |
| Unity, Godot | Unity: none; Godot PR unmerged | [FP:S71], [V29] |
| PS5 Trigger Effect Intensity | Setting exists; Sony lists no levels or scaling; press says Strong, Medium, Weak, Off; one emulator guessed 1, 2/3, 1/3 | [V26], [V31] |

Cross-implementation disagreements are tabulated in section 8.

## 3. The parameter corpus

**Scope and honesty.** 438 rows from 34 open-source GitHub repositories (35 source IDs, CS01 to CS35, because DS5 Dongle Studio gives two datasets), read from the actual source files in shallow clones by the corpus agent; a second script recomputed the summary and matched, and no row is outside the Sony ranges after conversion. The checkpoint's earlier statistics table (about 40 rows) came from rows whose notes did not survive; this corpus supersedes it, and the two differ (for example per-shot kick median, below).

Conventions (from the corpus notes): zones 0 to 9, strength and amplitude 1 to 8, frequency in Hz. DSX-scale values are used as the Sony scale unchanged (not verified against DSX). An "End" of 9 for Feedback, Vibration and Resistance is implied, not in the source. For Machine, the amplitude is a 0 to 7 field entered unconverted in "Str". **In Bow rows the "Amp" column holds the snap value, not an amplitude.** Legacy raw modes (0x01, 0x06, raw 0 to 255 stiffness) are not converted, so those rows have blank numeric columns. Percent-scale OpenDS5 profiles were converted with that app's own formulas (strength = ceil(percent x 8 / 100), zone = (percent + 5) / 10).

**Provenance matters.** Values are community choices, never a developer's tuned values, with one exception family: CS26 holds 42 effect files captured from native PS5-format games by DS5 Dongle Studio (a community tool; decoded by the corpus agent's script, and independently by me in the checkpoint, with matching results). Those are the closest thing to shipped developer values. AI-assisted repos found: Forza-Horizon-DualSense-Python (CS16) has CLAUDE.md and AGENTS.md; the OpenDS5 main repo has Claude co-authored commits, which affects CS28; the Control, Subnautica and Abiotic mods from the first pass say they were built from videos or with AI help. Everything else: no marker found, which is not proof of human authorship.

**Out-of-range values in sources** (so do not copy blindly): DOOM chaingun L2 vibration amplitude 10 (masked to 2 by the library), Truck-Sim-AT resistance force up to 10, and the RE2 mod maps "weapon", "bow", "click" to DSX mode ids that other mods use for GameCube, VerySoft and Soft, so its start, stop, force and snap values may be ignored by DSX. The tpetsas raw byte strings (for example 60,71,56,128,195,210,255) decode to zone masks above zone 9 and were left undecoded.

### 3.1 Summary by archetype (min to max, median, n = rows with that value)

| Archetype | Rows | Repos | Start zone | End zone | Strength | Freq Hz | Amplitude | Kick ms |
|---|---|---|---|---|---|---|---|---|
| Pistol or semi-auto | 46 | 16 | 0-9 (2) n=37 | 1-9 (7) n=37 | 1-8 (6) n=36 | 1-100 (50) n=3 | 2-8 (7) n=6 | 11-67 (50) n=3 |
| Automatic | 34 | 12 | 0-9 (3) n=29 | 3-9 (9) n=27 | 1-8 (5.5) n=14 | 1-40 (14) n=24 | 4-8 (6) n=17 | 12-100 (100) n=3 |
| Shotgun | 16 | 8 | 0-9 (1) n=14 | 3-9 (5.5) n=14 | 1-8 (8) n=13 | 6-100 (53) n=2 | 5-8 (8) n=4 | 34-83 (58.5) n=2 |
| Sniper or bolt | 9 | 6 | 1-7 (2) n=5 | 3-9 (8) n=5 | 0-7 (2) n=4 | 8-184 (40) n=4 | none | none |
| Bow or charge | 18 | 6 | 0-8 (2) n=18 | 3-9 (7.5) n=18 | 2-8 (7) n=18 | none | 4-8 (8) n=5 | none |
| Heavy | 33 | 11 | 0-9 (2) n=25 | 3-9 (9) n=25 | 1-8 (6.5) n=22 | 10-184 (87.5) n=8 | 1-8 (6) n=5 | 67-83 (75) n=2 |
| Energy | 26 | 7 | 0-9 (2) n=21 | 3-9 (8) n=21 | 0-8 (3) n=16 | 8-100 (50) n=7 | 3-4 (4) n=3 | 67 n=1 |
| Melee (light and heavy) | 37 | 10 | 0-8 (1) n=34 | 3-9 (9) n=34 | 1-8 (3.5) n=30 | 40-100 (57.5) n=6 | 4-8 (5.5) n=4 | none |
| Block | 14 | 5 | 0-7 (1) n=14 | 3-9 (9) n=14 | 1-8 (2) n=13 | 40 n=1 | 2 n=1 | none |
| Dry-fire or empty | 12 | 7 | 0-6 (5) n=8 | 7-8 (8) n=6 | 1-8 (6) n=8 | none | none | none |
| Reload | 1 | 1 | 5 | 6 | 4 | none | 4 | none |
| Aim on L2 | 59 | 14 | 0-9 (2.5) n=48 | 3-9 (9) n=48 | 0-8 (4) n=41 | 8-100 (30) n=7 | 5-8 (5) n=5 | none |
| Vehicle: throttle | 31 | 17 | 0-8 (1) n=16 | 9 n=16 | 2-8 (6) n=14 | 10-255 (32) n=19 | 3-6 (4.5) n=2 | 16-120 (68) n=2 |
| Vehicle: brake | 18 | 14 | 0-3 (0) n=12 | 4-9 (9) n=12 | 1-8 (7) n=13 | 19-140 (27.5) n=4 | none | none |
| Vehicle: ABS and slip | 11 | 9 | 0-6 (0.5) n=8 | 9 n=8 | 7-8 (7) n=5 | 10-40 (23.5) n=10 | 3-8 (7) n=3 | 150 n=1 |
| Vehicle: gear shift | 5 | 5 | 3 n=1 | 9 n=1 | none | 10-120 (20) n=5 | 4 n=1 | 32-180 (90) n=5 |
| Other (not tabulated below) | 68 | 17 | 0-8 (3) | 3-9 (9) | 1-8 (4) | 1-180 (30) | 1-8 (5) | 51-300 (185) |

Cautions on reading the medians: the sniper strength minimum of 0 comes from unconverted Machine amplitude fields; "End 9" medians are mostly implied; Hz and kick columns have very small n for guns (n = 2 to 3), so the per-shot kick numbers for guns are a handful of rows (RE2, plus native captures), not a population. The checkpoint's earlier kick medians (pistol about 38 ms n=7, shotgun about 105 ms n=6, automatic pulse about 36 ms n=7) cannot be re-derived and conflict with these (pistol 50, shotgun 58.5, automatic 100); treat the kick length range 11 to 100 ms as the evidence, not any median.

**Reading across archetypes (descriptive, not causal).**
- Hand-built mod guns favour early start zones (0 to 3) and strong settings (pistol median strength 6, shotgun 8): mods are tuned to be unmistakable. Native PS5 captures (CS26) are milder and later: the commonest gun wall is zones 2 to 3 at strength 1 to 5, with strength 8 mostly for shotgun-like weapons and heavies (Rift Apart, Pragmata Riot Blaster).
- Native captures often pair a Weapon wall with a very short all-zone Vibration after it (TLOU 11 to 12 ms at frequency byte 1, DOOM The Dark Ages pump action 34 ms, Spider-Man 51 ms at 180) [CS26]. Mods rarely do per-shot kicks at all (RE2 at 50 to 67 ms is the explicit case).
- Dry-fire in natives is a late light wall (Indiana Jones empty: zones 6 to 7, strength 1; Returnal: zones 6 to 7, strength 1 plus a light resting Feedback at zone 9) [CS26]; Dying Light 1 makes empty identical to loaded for pistols; Dead Space and DOOM use a GameCube click preset for empty. Almost nobody models reload.
- Melee in natives is a graded ramp (Oblivion Remastered sword: Feedback zones 1 to 3 at strength 2, 3 to 6 at 3, 6 to 9 at 6) [CS26]; mods put melee at start 0 to 1, strength 1 to 8, median 3.5.
- Vehicles: raw 0 to 255 stiffness and legacy vibration dominate; ABS frequencies 10 to 40 Hz; gear-shift bursts 32 to 180 ms.

### 3.2 Tables by archetype

Rows exactly as the corpus lists them (params trimmed to 60 characters; "Src" IDs are defined in section 9). The 68 "Other" rows (mostly Spider-Man, Stray, Crash Bandicoot and similar one-off actions) are in the summary but not tabulated here; all 438 rows with provenance and notes are in the corpus notes file (see 8.4).

#### 3.2 Pistol or semi-auto (46 rows, 17 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS01 | Control | Grip (pistol) | R2 | profile Soft | Rigid_A raw bytes 69,160,255 |  |  |  |  |  |  |
| CS02 | Dead Space (2023) | Plasma Cutter | R2 | profile Soft | Rigid_A raw 69,160,255 |  |  |  |  |  |  |
| CS02 | Dead Space (2023) | Hand Cannon | L2 | Resistance | {8,1} start,force | 8 | 9 | 1 |  |  |  |
| CS02 | Dead Space (2023) | Hand Cannon | R2 | Resistance | {2,1} | 2 | 9 | 1 |  |  |  |
| CS03 | DOOM (2016) | pistol | R2 | Bow | {1,4,3,2} | 1 | 4 | 3 |  | 2 |  |
| CS04 | GTA V | Pistol/SMG/AR/MG/Sniper/Shotgun gr | R2 | Bow | DoTrigger_Bow(R2,1,5,force 1..3 (lerp by accuracy),snap 1..3 | 1 | 5 | 3 |  | 3 |  |
| CS04 | Red Dead Redemption 2 | Revolver/pistol single action | R2 | Bow | DoTrigger_Bow(R2,0,1,force1=1+Lerp(0,7,degradation),force2 s | 0 | 1 | 8 |  | 8 |  |
| CS04 | Red Dead Redemption 2 | Revolver double action (hold) | R2 | Bow | Bow(R2,0,3,force 3+Lerp(0,5,degradation),same) | 0 | 3 | 8 |  | 8 |  |
| CS06 | Fallout 4 (DSXFallout4) | Regular gun fire | R2 | Soft preset | TriggerType 3 |  |  |  |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Repeatable single fire gun fire | R2 | SemiAutomaticGun | TriggerType 16 [2,7,8,0] start,end,force | 2 | 7 | 8 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Handguns (Matilda, M19, JMB, SLS,  | R2 | weapon | {start 0, stop 7, force 6} | 0 | 7 | 6 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Handguns | R2 | kick: vibration | VibrateTrigger intensity 50 (=Hz), duration 3 frames |  |  |  | 50 |  | 50 |
| CS07 | Resident Evil 2 Remake (REFr | Magnum Lightning Hawk | R2 | bow | {2,7,force 7,snap 6} | 2 | 7 | 7 |  | 6 |  |
| CS07 | Resident Evil 2 Remake (REFr | Magnum Lightning Hawk | R2 | kick: vibration | intensity 100 (Hz), 4 frames |  |  |  | 100 |  | 67 |
| CS10 | Dying Light 1 (WujekFoliarz  | Double-action revolver | R2 | Weapon | {3,5,8} | 3 | 5 | 8 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Single-action revolver | R2 | Weapon | {3,5,4} | 3 | 5 | 4 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Pistol | R2 | Weapon | {4,8,8} | 4 | 8 | 8 |  |  |  |
| CS21 | Devil May Cry 5 (niczapol dm | Nero Blue Rose / attack-large | R2 (mappable) | Weapon | weapon(4,8,scale_level(4)) | 4 | 8 | 4 |  |  |  |
| CS22 | Metal Gear Solid V: TPP / MG | Pistol (pistol and pistol2) | R2 | SemiAutomaticGun | {2,3,6} | 2 | 3 | 6 |  |  |  |
| CS22 | Metal Gear Solid V: TPP / MG | Revolver | R2 | SemiAutomaticGun | {2,3,7} | 2 | 3 | 7 |  |  |  |
| CS23 | Escape from Tarkov / SPT (dv | Single-fire guns (AR, carbine, mar | R2 | Hard preset | instructionType Hard, threshold 80 |  |  |  |  |  |  |
| CS24 | MGSV Ground Zeroes (WujekFol | Reticle zoomed, clip>0, L2>120 | R2 | Pulse_B raw | SetRightTrigger(Pulse_B,10,255,50) |  |  |  |  |  |  |
| CS25 | Half-Life: Alyx NoVR (WujekF | Pistol | R2 | Pulse raw | setTrigger(Pulse,thr 150,80,170); alt Pulse(255,160,200,100) |  |  |  |  |  |  |
| CS26 | Indiana Jones and the Great  | gun shooting | R2 | Weapon | bytes [37, 12, 0, 3, 0, 0, 0, 0, 0, 0, 0] | 2 | 3 | 4 |  |  |  |
| CS26 | Pragmata | Grip Gun | R2 | Weapon | bytes [37, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0] | 2 | 4 | 1 |  |  |  |
| CS26 | Returnal | R2 fire wall + resistance | R2 | Weapon | bytes [37, 192, 0, 0, 0, 0, 0, 0, 0, 0, 0] | 6 | 7 | 1 |  |  |  |
| CS26 | Returnal | R2 fire wall + resistance | R2 | Feedback | bytes [33, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0] | 9 | 9 | 1 |  |  |  |
| CS26 | The Last of Us Part I | R2 gun wall + vibration | R2 | Weapon | bytes [37, 20, 0, 3, 0, 0, 0, 0, 0, 0, 0] | 2 | 4 | 4 |  |  |  |
| CS26 | The Last of Us Part I | R2 gun wall + vibration | R2 | Vibration | bytes [38, 255, 3, 255, 255, 255, 63, 0, 0, 1, 0] | 0 | 9 |  | 1 | 8 | 11 |
| CS27 | Control | profile Control state 1/3 | R2 | Weapon | bytes [37, 4, 1, 7, 0, 0, 0, 0, 0, 0, 0] | 2 | 8 | 8 |  |  |  |
| CS27 | Control | profile Control state 2/3 | R2 | Weapon | bytes [37, 32, 1, 7, 0, 0, 0, 0, 0, 0, 0] | 5 | 8 | 8 |  |  |  |
| CS27 | Resident Evil 4 (remake) | profile RE4_Dualsense state 2/3 | R2 | Weapon | bytes [37, 64, 1, 7, 0, 0, 0, 0, 0, 0, 0] | 6 | 8 | 8 |  |  |  |
| CS27 | Resident Evil 4 (remake) | profile RE4_Dualsense state 3/3 | R2 | Feedback | bytes [33, 0, 3, 0, 0, 0, 63, 0, 0, 0, 0] | 8 | 9 | 8 |  |  |  |
| CS27 | Resident Evil 4 (remake) | profile RE4_Dualsense state 1/1 | L2 | Weapon | bytes [37, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0] | 2 | 3 | 1 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Gustave | R2 | Weapon | {"mode": "weapon", "startPercent": 30, "wallPercent": 65, "f | 3 | 7 | 5 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Maelle | R2 | Weapon | {"mode": "weapon", "startPercent": 20, "wallPercent": 45, "f | 2 | 5 | 4 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Sciel | R2 | Weapon | {"mode": "weapon", "startPercent": 35, "wallPercent": 80, "f | 4 | 8 | 8 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Verso | R2 | Weapon | {"mode": "weapon", "startPercent": 30, "wallPercent": 65, "f | 3 | 7 | 6 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | Micer | R2 | Weapon | {"mode": "weapon", "startPercent": 45, "wallPercent": 75, "f | 5 | 8 | 5 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | Boomstick | R2 | Weapon | {"mode": "weapon", "startPercent": 30, "wallPercent": 65, "f | 3 | 7 | 7 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | Loose Cannon | R2 | Weapon | {"mode": "weapon", "startPercent": 20, "wallPercent": 55, "f | 2 | 6 | 8 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | Kiss Kiss | R2 | Weapon | {"mode": "weapon", "startPercent": 25, "wallPercent": 60, "f | 3 | 6 | 8 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | X-1 Demousifier | R2 | Weapon | {"mode": "weapon", "startPercent": 35, "wallPercent": 80, "f | 4 | 8 | 8 |  |  |  |
| CS28 | NieR Replicant | base | R2 | Weapon | {"mode": "weapon", "startPercent": 0, "wallPercent": 30, "fo | 0 | 3 | 3 |  |  |  |
| CS29 | Generic presets (marcoswferr | FPS tactical weapon break | R2 | Weapon | {2,6,8} | 2 | 6 | 8 |  |  |  |
| CS35 | Nihility (hababa2, engine in | Both triggers weapon effect (conte | L2+R2 | Weapon (normalized 0-1 | startPosition 0.2, endPosition 0.4, strength 0.8 |  |  |  |  |  |  |

#### 3.3 Automatic (34 rows, 12 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS01 | Control | Spin (SMG) | R2 | Vibration | {3,4,14} pos,amp,freq | 3 | 9 |  | 14 | 4 |  |
| CS02 | Dead Space (2023) | Pulse Rifle | R2 | MultiplePositionVibrat | {14,0,1,2,3,4,5,6,7,7,8} freq + 10 per-zone amps | 1 | 9 |  | 14 | 8 |  |
| CS03 | DOOM (2016) | heavy_rifle_heavy_ar | R2 | MultiplePositionVibrat | {14,0,1,2,3,4,5,6,7,8,8} | 1 | 9 |  | 14 | 8 |  |
| CS03 | DOOM (2016) | heavy_rifle_heavy_ar_mod | R2 | MultiplePositionVibrat | {15,0,1,4,6,7,8,8,7,6,4} | 1 | 9 |  | 15 | 8 |  |
| CS03 | DOOM (2016) | chaingun | R2 | MultiplePositionVibrat | {11,1,3,5,7,7,8,8,8,8,8} | 0 | 9 |  | 11 | 8 |  |
| CS03 | DOOM (2016) | chaingun_mod | R2 | MultiplePositionVibrat | {21,1,3,5,7,7,8,8,8,8,8} | 0 | 9 |  | 21 | 8 |  |
| CS04 | GTA V | Weapon groups with fire rate >2/s | R2 | AutomaticGun | DoTrigger_AutomaticGun(R2,0,Lerp(5,8,weaponDamage),fireRate= | 0 |  | 8 |  |  |  |
| CS04 | Red Dead Redemption 2 | Gatling / Maxim gun firing | L2+R2 | AutomaticGun | DoTrigger_AutomaticGun(0,8,iMax=20) then Wait(100) | 0 |  | 8 | 20 |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Automatic gun fire | R2 | VibrateTrigger | TriggerType 8 [10,0,0,0] |  |  |  | 10 |  |  |
| CS07 | Resident Evil 2 Remake (REFr | SMG MQ 11 | R2 | bow | {2,5,force 4,snap 6} | 2 | 5 | 4 |  | 6 |  |
| CS07 | Resident Evil 2 Remake (REFr | SMG MQ 11 | R2 | kick: vibration | intensity 15 (Hz), 6 frames (refreshed each shot) |  |  |  | 15 |  | 100 |
| CS07 | Resident Evil 2 Remake (REFr | SMG LE 5 | R2 | bow | {2,5,4,6} | 2 | 5 | 4 |  | 6 |  |
| CS07 | Resident Evil 2 Remake (REFr | SMG LE 5 | R2 | kick: vibration | intensity 25 (Hz), 6 frames |  |  |  | 25 |  | 100 |
| CS07 | Resident Evil 2 Remake (REFr | Minigun | R2 | resistance | {0,2} | 0 | 9 | 2 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Minigun | R2 | kick: vibration | intensity 40 (Hz), duration 30 frames ('motor breathes') |  |  |  | 40 |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Automatic rifle | R2 | Vibration | {6,8,10} | 6 | 9 |  | 10 | 8 |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Submachine gun | R2 | Vibration | {6,8,15} | 6 | 9 |  | 15 | 8 |  |
| CS22 | Metal Gear Solid V: TPP / MG | Automatic rifle (TPP + MGO x2) | R2 | AutomaticGun | {3,6,11} start,strength,freq | 3 | 9 | 6 | 11 |  |  |
| CS22 | Metal Gear Solid V: TPP / MG | Machine gun (TPP + MGO x2) | R2 | AutomaticGun | {3,8,13} | 3 | 9 | 8 | 13 |  |  |
| CS22 | Metal Gear Solid V: TPP / MG | Submachine gun | R2 | AutomaticGun | {3,8,15} | 3 | 9 | 8 | 15 |  |  |
| CS23 | Escape from Tarkov / SPT (dv | Full-auto / burst | R2 | AutomaticGun | start 0, strength 8, frequency 10, threshold 80 | 0 | 9 | 8 | 10 |  |  |
| CS25 | Half-Life: Alyx NoVR (WujekF | SMG | R2 | Pulse_B raw | setTrigger(Pulse_B,thr 150,10,255,80) |  |  |  |  |  |  |
| CS26 | Days Gone | AK47 shoot | R2 | Weapon | bytes [37, 136, 0, 4, 0, 0, 0, 0, 0, 0, 0] | 3 | 7 | 5 |  |  |  |
| CS26 | DOOM: The Dark Ages | Shredder | R2 | Weapon | bytes [37, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0] | 2 | 3 | 1 |  |  |  |
| CS26 | Ratchet & Clank: Rift Apart | Sprinkler | R2 | Feedback | bytes [33, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0] | 9 | 9 | 1 |  |  |  |
| CS26 | Ratchet & Clank: Rift Apart | Sprinkler | R2 | Weapon | bytes [37, 72, 0, 7, 0, 0, 0, 0, 0, 0, 0] | 3 | 6 | 8 |  |  |  |
| CS26 | The Last of Us Part I | R2 wall + vibration (rifle) | R2 | Weapon | bytes [37, 40, 0, 4, 0, 0, 0, 0, 0, 0, 0] | 3 | 5 | 5 |  |  |  |
| CS26 | The Last of Us Part I | R2 wall + vibration (rifle) | R2 | Vibration | bytes [38, 255, 3, 255, 255, 255, 63, 0, 0, 1, 0] | 0 | 9 |  | 1 | 8 | 12 |
| CS28 | MOUSE: P.I. For Hire | Devarnisher | R2 | Vibration | {"mode": "vibration", "startPercent": 35, "forcePercent": 55 | 4 | 9 |  | 15 | 5 |  |
| CS28 | MOUSE: P.I. For Hire | James Gun | R2 | Vibration | {"mode": "vibration", "startPercent": 30, "forcePercent": 60 | 3 | 9 |  | 22 | 5 |  |
| CS28 | MOUSE: P.I. For Hire | Jar-Head | R2 | Vibration | {"mode": "vibration", "startPercent": 35, "forcePercent": 40 | 4 | 9 |  | 12 | 4 |  |
| CS28 | MOUSE: P.I. For Hire | Portable Freezer | R2 | Vibration | {"mode": "vibration", "startPercent": 25, "forcePercent": 45 | 3 | 9 |  | 10 | 4 |  |
| CS28 | MOUSE: P.I. For Hire | D-Namite | R2 | Vibration | {"mode": "vibration", "startPercent": 25, "forcePercent": 45 | 3 | 9 |  | 10 | 4 |  |
| CS28 | MOUSE: P.I. For Hire | Hellrazor | R2 | Vibration | {"mode": "vibration", "startPercent": 15, "forcePercent": 65 | 2 | 9 |  | 18 | 6 |  |

#### 3.4 Shotgun (16 rows, 8 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS01 | Control | Shatter (shotgun) | R2 | SlopeFeedback | {0,5,1,8} startPos,endPos,startStr,endStr | 0 | 5 | 8 |  |  |  |
| CS02 | Dead Space (2023) | Force Gun | R2 | Bow | {0,4,8,8} start,end,force,snap | 0 | 4 | 8 |  | 8 |  |
| CS03 | DOOM (2016) | shotgun | R2 | Bow | {0,4,8,8} | 0 | 4 | 8 |  | 8 |  |
| CS03 | DOOM (2016) | shotgun_mod | R2 | MultiplePositionFeedba | {4,7,0,2,4,6,0,3,6,0} per-zone strengths | 0 | 8 | 7 |  |  |  |
| CS03 | DOOM (2016) | double_barrel | R2 | SlopeFeedback | {0,8,8,1} | 0 | 8 | 8 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Shotgun W-870 | R2 | bow | {0,6,force 6,snap 5} | 0 | 6 | 6 |  | 5 |  |
| CS07 | Resident Evil 2 Remake (REFr | Shotgun W-870 | R2 | kick: vibration | intensity 100 (Hz), 5 frames |  |  |  | 100 |  | 83 |
| CS10 | Dying Light 1 (WujekFoliarz  | Shotgun | R2 | Weapon | {3,7,8} | 3 | 7 | 8 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Double-barrel shotgun | R2 | Weapon | {2,4,8} | 2 | 4 | 8 |  |  |  |
| CS22 | Metal Gear Solid V: TPP / MG | Shotgun | R2 | SemiAutomaticGun | {2,3,8} | 2 | 3 | 8 |  |  |  |
| CS25 | Half-Life: Alyx NoVR (WujekF | Shotgun | R2 | Pulse_AB raw | setTrigger(Pulse_AB,thr 150,255,0,255,255,255) |  |  |  |  |  |  |
| CS26 | DOOM: The Dark Ages | Pump action (shotgun) | R2 | Weapon | bytes [37, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0] | 2 | 3 | 1 |  |  |  |
| CS26 | DOOM: The Dark Ages | Pump action (shotgun) | R2 | Vibration | bytes [38, 255, 3, 255, 255, 255, 63, 0, 0, 6, 0] | 0 | 9 |  | 6 | 8 | 34 |
| CS26 | Pragmata | Riot Blaster | R2 | Weapon | bytes [37, 20, 0, 7, 0, 0, 0, 0, 0, 0, 0] | 2 | 4 | 8 |  |  |  |
| CS26 | Ratchet & Clank: Rift Apart | Shatter Blast | R2 | Weapon | bytes [37, 72, 0, 7, 0, 0, 0, 0, 0, 0, 0] | 3 | 6 | 8 |  |  |  |
| CS26 | Ratchet & Clank: Rift Apart | Shatter Blast | R2 | Feedback | bytes [33, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0] | 9 | 9 | 1 |  |  |  |

#### 3.5 Sniper or bolt (9 rows, 6 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS01 | Control | Pierce (railgun) | L2 | Machine | {1,8,3,3,184,0} start,end,ampA,ampB,freq,period | 1 | 8 | 3 | 184 |  |  |
| CS01 | Control | Pierce (railgun) | R2 | Pulse_B custom | raw 238,215,66,120,43,160,215 |  |  |  |  |  |  |
| CS03 | DOOM (2016) | gauss_rifle | L2 | Machine | {7,9,0,1,8,1} | 7 | 9 | 0 | 8 |  |  |
| CS03 | DOOM (2016) | gauss_rifle | R2 | Galloping | {1,3,1,6,40} | 1 | 3 |  | 40 |  |  |
| CS03 | DOOM (2016) | gauss_rifle_mod | L2 | Machine | {4,9,1,2,40,0} | 4 | 9 | 1 | 40 |  |  |
| CS04 | GTA V | Low fire-rate weapon recoil | R2 | CustomRigid | DoTrigger_CustomRigid(R2,0,Lerp(8,196,dmg),Lerp(8,196,accura |  |  |  |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Bolt action gun fire | R2 | VeryHard preset | TriggerType 5 |  |  |  |  |  |  |
| CS22 | Metal Gear Solid V: TPP / MG | Sniper rifle | R2 | SemiAutomaticGun | {2,3,7} start,end,force | 2 | 3 | 7 |  |  |  |
| CS23 | Escape from Tarkov / SPT (dv | Sniper rifle single | R2 | VeryHard preset | instructionType VeryHard |  |  |  |  |  |  |

#### 3.6 Bow or charge (18 rows, 7 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | Two-handed bow draw | R2 | Bow | TriggerType 14 [0,8,2,8] start,end,force,snap | 0 | 8 | 2 |  | 8 |  |
| CS06 | Fallout 4 (DSXFallout4) | Bow fire | R2 | Bow | [0,8,4,8] | 0 | 8 | 4 |  | 8 |  |
| CS06 | Fallout 4 (DSXFallout4) | Custom wood bow fire | R2 | Bow | [0,8,4,8] | 0 | 8 | 4 |  | 8 |  |
| CS08 | Zelda Twilight Princess PC p | Bow aiming (and horse/canoe bow) | R2 | Bow | trigger_bow(1,8,strength s(6),snap s(8)); s()=scale by Trigg | 1 | 8 | 6 |  | 8 |  |
| CS08 | Zelda Twilight Princess PC p | Slingshot aiming | R2 | Bow | trigger_bow(1,6,s(3),s(4)) | 1 | 6 | 3 |  | 4 |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Crossbow | R2 | Weapon | {2,5,8} start,end,strength | 2 | 5 | 8 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Bow (draw) | R2 | SlopeFeedback | {1,9,1,8} | 1 | 9 | 8 |  |  |  |
| CS26 | Kena: Bridge of Spirits | bow draw/break/resist | L2/R2 | Bow | bytes [34, 34, 0, 61, 0, 0, 0, 0, 0, 0, 0] | 1 | 5 | 6 |  |  |  |
| CS26 | Kena: Bridge of Spirits | bow draw/break/resist | L2/R2 | Weapon | bytes [37, 192, 0, 7, 0, 0, 0, 0, 0, 0, 0] | 6 | 7 | 8 |  |  |  |
| CS26 | Kena: Bridge of Spirits | bow draw/break/resist | L2/R2 | Feedback | bytes [33, 0, 3, 0, 0, 0, 63, 0, 0, 0, 0] | 8 | 9 | 8 |  |  |  |
| CS26 | (community effect: bow pull  | bow pull | R2 | Feedback | bytes [33, 14, 0, 216, 6, 0, 0, 0, 0, 0, 0] | 1 | 3 | 4 |  |  |  |
| CS26 | (community effect: bow pull  | bow pull | R2 | Feedback | bytes [33, 120, 0, 0, 218, 22, 0, 0, 0, 0, 0] | 3 | 6 | 6 |  |  |  |
| CS26 | (community effect: bow pull  | bow pull | R2 | Bow | bytes [34, 64, 1, 63, 0, 0, 0, 0, 0, 0, 0] | 6 | 8 | 8 |  |  |  |
| CS27 | Resident Evil 4 (remake) | profile RE4_Dualsense state 1/3 | R2 | Bow | bytes [34, 16, 1, 63, 0, 0, 0, 0, 0, 0, 0] | 4 | 8 | 8 |  |  |  |
| CS27 | Shadow of the Tomb Raider | profile Shadow_of_the_Tomb_Raider  | R2 | Bow | bytes [34, 64, 1, 63, 0, 0, 0, 0, 0, 0, 0] | 6 | 8 | 8 |  |  |  |
| CS27 | Stray | profile Stray state 2/3 | R2 | Bow | bytes [34, 20, 0, 63, 0, 0, 0, 0, 0, 0, 0] | 2 | 4 | 8 |  |  |  |
| CS27 | Stray | profile Stray state 2/3 | L2 | Bow | bytes [34, 20, 0, 63, 0, 0, 0, 0, 0, 0, 0] | 2 | 4 | 8 |  |  |  |
| CS32 | Songs for a Hero (patrickdea | Crossbow fire | bound | Weapon | Weapon(3,6,max(1,s-1)) | 3 | 6 | 2 |  |  |  |

#### 3.7 Heavy (33 rows, 11 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS01 | Control | Charge (rocket launcher) | R2 | Rigid_A custom | raw 209,42,232,192,232,209,232 |  |  |  |  |  |  |
| CS01 | Control | Surge (sticky launcher) | L2 | Feedback | {3,3} pos,strength | 3 | 9 | 3 |  |  |  |
| CS01 | Control | Surge (sticky launcher) | R2 | profile VeryHard | Rigid_A raw 16,160,255,255,255,255,255 |  |  |  |  |  |  |
| CS02 | Dead Space (2023) | Ripper | L2 | Machine | {1,8,3,3,184,0} | 1 | 8 | 3 | 184 |  |  |
| CS02 | Dead Space (2023) | Ripper | R2 | Pulse_B custom | raw 238,215,66,120,43,160,215 |  |  |  |  |  |  |
| CS02 | Dead Space (2023) | Ripper with saw | L2 | Machine | {1,9,7,7,75,0} | 1 | 9 | 7 | 75 |  |  |
| CS03 | DOOM (2016) | rocket_launcher | R2 | Bow | {0,3,8,8} | 0 | 3 | 8 |  | 8 |  |
| CS03 | DOOM (2016) | rocket_launcher_mod | R2 | Rigid_A custom | raw 209,42,232,192,232,209,232 |  |  |  |  |  |  |
| CS04 | GTA V | Minigun spin-up/firing | L2+R2 | Machine | DoTrigger_Machine(1,9,1,3,freq=20 counting 0..20,period 100) | 1 | 9 | 1 | 20 |  |  |
| CS04 | GTA V | Heavy non-minigun | R2 | Bow | ApplyAutomaticWeaponHandling(...,1,5,force 1,snap 1) | 1 | 5 | 1 |  | 1 |  |
| CS04 | Red Dead Redemption 2 | Lasso caught target | L2+R2 | Hardest | TriggerMode.Hardest no params |  |  |  |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Grenade throw / mine place | R2 | Resistance | [0,4,0,0] | 0 | 9 | 4 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Grenade launcher GM 79 | R2 | resistance | {0,5} | 0 | 9 | 5 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Grenade launcher GM 79 | R2 | kick: vibration | intensity 100 (Hz), 4 frames |  |  |  | 100 |  | 67 |
| CS07 | Resident Evil 2 Remake (REFr | Rocket launcher ATM-4 / Anti-Tank  | R2 | resistance | {0,6} | 0 | 9 | 6 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Rocket launcher | R2 | kick: vibration | intensity 120 (Hz), 5 frames |  |  |  | 120 |  | 83 |
| CS07 | Resident Evil 2 Remake (REFr | Hand/flash grenade | R2 | resistance | {0,4} | 0 | 9 | 4 |  |  |  |
| CS08 | Zelda Twilight Princess PC p | Clawshot / boomerang / hawk / iron | R2 | Weapon | trigger_weapon(3,6,s(6)) | 3 | 6 | 6 |  |  |  |
| CS08 | Zelda Twilight Princess PC p | Iron boots equipped | L2+R2 | Feedback | trigger_feedback(0,s(8)) | 0 | 9 | 8 |  |  |  |
| CS22 | Metal Gear Solid V: TPP / MG | Grenade launcher | R2 | SemiAutomaticGun | {2,3,8} | 2 | 3 | 8 |  |  |  |
| CS23 | Escape from Tarkov / SPT (dv | Grenade launcher | R2 | Rigid preset | instructionType Rigid |  |  |  |  |  |  |
| CS26 | God of War Ragnarok | axe blades throw | L2 | Vibration | bytes [38, 0, 3, 0, 0, 0, 45, 0, 0, 10, 0] | 8 | 9 |  | 10 | 6 |  |
| CS26 | God of War Ragnarok | axe spear | L2 | Vibration | bytes [38, 0, 3, 0, 0, 0, 9, 0, 0, 45, 0] | 8 | 9 |  | 45 | 2 |  |
| CS26 | God of War (2018) | R2 axe throw/attack | R2 | Feedback | bytes [33, 12, 0, 192, 15, 0, 0, 0, 0, 0, 0] | 2 | 3 | 8 |  |  |  |
| CS26 | God of War (2018) | R2 axe throw/attack | R2 | Bow | bytes [34, 160, 0, 63, 0, 0, 0, 0, 0, 0, 0] | 5 | 7 | 8 |  |  |  |
| CS26 | Ratchet & Clank: Rift Apart | Executor | R2 | Weapon | bytes [37, 32, 1, 7, 0, 0, 0, 0, 0, 0, 0] | 5 | 8 | 8 |  |  |  |
| CS26 | Ratchet & Clank: Rift Apart | Executor | R2 | Feedback | bytes [33, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0] | 9 | 9 | 1 |  |  |  |
| CS26 | (community effect: hard push | hard push | L2/R2 | Bow | bytes [34, 48, 0, 63, 0, 0, 0, 0, 0, 0, 0] | 4 | 5 | 8 |  |  |  |
| CS26 | (community effect: hard push | hard push | L2/R2 | Vibration | bytes [38, 192, 1, 0, 0, 252, 7, 0, 0, 100, 0] | 6 | 8 |  | 100 | 8 |  |
| CS26 | (community effect: hard push | hard push | L2/R2 | Feedback | bytes [33, 0, 3, 0, 0, 0, 63, 0, 0, 0, 0] | 8 | 9 | 8 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Lune | R2 | SlopeFeedback | {"mode": "slope", "startPercent": 20, "endPercent": 90, "sta | 2 | 9 | 5 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Monoco | R2 | SlopeFeedback | {"mode": "slope", "startPercent": 25, "endPercent": 95, "sta | 3 | 9 | 8 |  |  |  |
| CS28 | (generic showcase) | base | R2 | SlopeFeedback | {"mode": "slope", "startPercent": 20, "endPercent": 90, "sta | 2 | 9 | 8 |  |  |  |

#### 3.8 Energy (26 rows, 7 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS02 | Dead Space (2023) | Flamethrower | R2 | Galloping | {2,9,1,2,80} start,end,foot1,foot2,freq | 2 | 9 |  | 80 |  |  |
| CS02 | Dead Space (2023) | Line Gun | R2 | SlopeFeedback | {0,8,8,1} | 0 | 8 | 8 |  |  |  |
| CS02 | Dead Space (2023) | Contact Beam | L2 | Machine | {7,9,0,1,8,1} | 7 | 9 | 0 | 8 |  |  |
| CS02 | Dead Space (2023) | Contact Beam | R2 | Galloping | {1,3,1,6,40} | 1 | 3 |  | 40 |  |  |
| CS02 | Dead Space (2023) | Contact Beam (active) | R2 | Pulse_B custom | raw 109,54,66,80,43,80,80 |  |  |  |  |  |  |
| CS03 | DOOM (2016) | plasma_rifle | R2 | Vibration | {0,4,10} pos,amp,freq | 0 | 9 |  | 10 | 4 |  |
| CS03 | DOOM (2016) | bfg | R2 | Pulse_AB custom | raw 18,197,35,58,90,120,138 |  |  |  |  |  |  |
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | Magic (spell cast) | L2+R2 | VibrateTriggerPulse pr | TriggerType 11 |  |  |  |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Charging-reload gun (laser) fire | R2 | Machine | TriggerType 18 [0,9,7,7] | 0 | 9 | 7 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Charging attack gun / hold-input g | R2 | VibrateTriggerPulse pr | TriggerType 11 |  |  |  |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Chemical Flamethrower | R2 | resistance | {0,3} | 0 | 9 | 3 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Spark Shot | R2 | weapon | {2,7,force 5} | 2 | 7 | 5 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Spark Shot | R2 | kick: vibration | intensity 50 (Hz), 4 frames |  |  |  | 50 |  | 67 |
| CS21 | Devil May Cry 5 (niczapol dm | Nero Exceed charge | L2 or R2 (mappable) | Vibration | vibration(0, amp=clamp(int(max(analog*0.5,0.2)*8),1,4), 76) | 0 | 9 |  | 76 | 4 |  |
| CS26 | Days Gone | Gas (bow-mode pulses) | R2 | Bow | bytes [34, 136, 0, 25, 0, 0, 0, 0, 0, 0, 0] | 3 | 7 | 2 |  |  |  |
| CS26 | Days Gone | Gas (bow-mode pulses) | R2 | Bow | bytes [34, 4, 1, 3, 0, 0, 0, 0, 0, 0, 0] | 2 | 8 | 4 |  |  |  |
| CS26 | DOOM: The Dark Ages | Accelerator | R2 | Weapon | bytes [37, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0] | 2 | 3 | 1 |  |  |  |
| CS26 | Pragmata | charge blaster + resistance | R2 | Feedback | bytes [33, 254, 3, 144, 36, 73, 18, 0, 0, 0, 0] | 1 | 9 | 3 |  |  |  |
| CS26 | Pragmata | charge blaster + resistance | R2 | Weapon | bytes [37, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0] | 2 | 4 | 1 |  |  |  |
| CS26 | Pragmata | charge blaster | R2 | Weapon | bytes [37, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0] | 2 | 4 | 1 |  |  |  |
| CS26 | Ratchet & Clank: Rift Apart | Lightning Rod | R2 | Weapon | bytes [37, 72, 0, 7, 0, 0, 0, 0, 0, 0, 0] | 3 | 6 | 8 |  |  |  |
| CS26 | Ratchet & Clank: Rift Apart | Lightning Rod | R2 | Feedback | bytes [33, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0] | 9 | 9 | 1 |  |  |  |
| CS26 | Ratchet & Clank: Rift Apart | Negatron Collider | R2 | Feedback | bytes [33, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0] | 9 | 9 | 1 |  |  |  |
| CS26 | Ratchet & Clank: Rift Apart | Negatron Collider | R2 | Weapon | bytes [37, 72, 0, 7, 0, 0, 0, 0, 0, 0, 0] | 3 | 6 | 8 |  |  |  |
| CS26 | Spyro Reignited Trilogy | fire | R2 | Vibration | bytes [38, 124, 0, 128, 36, 9, 0, 0, 0, 100, 0] | 2 | 6 |  | 100 | 3 |  |
| CS26 | Spyro Reignited Trilogy | fire | R2 | Bow | bytes [34, 64, 1, 63, 0, 0, 0, 0, 0, 0, 0] | 6 | 8 | 8 |  |  |  |

#### 3.9 Melee (light and heavy) (37 rows, 10 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS03 | DOOM (2016) | fists / fists_berserk | R2 | profile Choppy | raw 2,39,33,39,38,2 |  |  |  |  |  |  |
| CS03 | DOOM (2016) | chainsaw | L2 | Machine | {1,9,1,5,100,0} | 1 | 9 | 1 | 100 |  |  |
| CS03 | DOOM (2016) | chainsaw | R2 | Machine | {1,9,7,7,65,0} | 1 | 9 | 7 | 65 |  |  |
| CS04 | GTA V | Melee/Unarmed/Thrown/Petrol can | L2 | Resistance | DoTrigger_Resistance(L2,Lerp(7,4,dmg),Lerp(1,4,dmg)) | 7 | 9 | 4 |  |  |  |
| CS04 | GTA V | Melee/Unarmed/Thrown/Petrol can | R2 | Resistance | DoTrigger_Resistance(R2,Lerp(7,3,dmg),Lerp(1,8,dmg)) | 7 | 9 | 8 |  |  |  |
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | One-handed axe (both triggers) | L2+R2 | Resistance | TriggerType 13 params [0,1,0,0] | 0 | 9 | 1 |  |  |  |
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | One-handed mace | L2+R2 | Resistance | [0,2,0,0] | 0 | 9 | 2 |  |  |  |
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | Staff | L2+R2 | Resistance | [0,3,0,0] | 0 | 9 | 3 |  |  |  |
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | Two-handed sword attack | R2 | Resistance | [0,3,0,0] | 0 | 9 | 3 |  |  |  |
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | Two-handed axe/mace attack | R2 | Resistance | [0,3,0,0] | 0 | 9 | 3 |  |  |  |
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | Bow bash | L2+R2 | Resistance | [0,1,0,0] | 0 | 9 | 1 |  |  |  |
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | One-handed sword/dagger | L2+R2 | GameCube preset | TriggerType 1 |  |  |  |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Hand to hand attack | R2 | Resistance | [0,2,0,0] | 0 | 9 | 2 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | 1H sword/dagger/axe/mace attack | R2 | Resistance | [0,2,0,0] | 0 | 9 | 2 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | 2H sword/axe attack | R2 | Resistance | [0,3,0,0] | 0 | 9 | 3 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Staff attack | R2 | Resistance | [0,3,0,0] | 0 | 9 | 3 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Combat knife | R2 | off | no effect |  |  |  |  |  |  |
| CS08 | Zelda Twilight Princess PC p | Spin-attack charge | R2 | Vibration | trigger_vibration(0,s(5),40) | 0 | 9 |  | 40 | 5 |  |
| CS10 | Dying Light 1 (WujekFoliarz  | One-handed sharp melee | R2 | MultiplePositionFeedba | {0,0,1,0,0,1,0,0,8,0} per-zone strengths | 2 | 8 | 8 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Two-handed melee | R2 | Feedback | {0,8} pos,strength | 0 | 9 | 8 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | One-handed blunt | R2 | Feedback | {4,6} | 4 | 9 | 6 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Knife | R2 | SlopeFeedback | {7,9,7,7} | 7 | 9 | 7 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Fists | R2 | MultiplePositionFeedba | {6,8,0,0,0,4,0,0,0,0} | 0 | 5 | 8 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Chainsaw | R2 | Vibration | {5,8,40} pos,amp,freq | 5 | 9 |  | 40 | 8 |  |
| CS21 | Devil May Cry 5 (niczapol dm | Dante weapon 0 | R2 (mappable) | Weapon | weapon(4,5,4) | 4 | 5 | 4 |  |  |  |
| CS21 | Devil May Cry 5 (niczapol dm | Dante weapon 1 | R2 (mappable) | Weapon | weapon(4,8,4) | 4 | 8 | 4 |  |  |  |
| CS21 | Devil May Cry 5 (niczapol dm | Dante weapons 2/3/4 | R2 (mappable) | Weapon | weapon(2,8,5) | 2 | 8 | 5 |  |  |  |
| CS21 | Devil May Cry 5 (niczapol dm | Dante weapon 5 | R2 (mappable) | Vibration | vibration(0,4,76) | 0 | 9 |  | 76 | 4 |  |
| CS26 | Dishonored 2 | bow/wall/resist sequence (sword) | R2 | Bow | bytes [34, 16, 1, 63, 0, 0, 0, 0, 0, 0, 0] | 4 | 8 | 8 |  |  |  |
| CS26 | Dishonored 2 | bow/wall/resist sequence (sword) | R2 | Weapon | bytes [37, 64, 1, 7, 0, 0, 0, 0, 0, 0, 0] | 6 | 8 | 8 |  |  |  |
| CS26 | Dishonored 2 | bow/wall/resist sequence (sword) | R2 | Feedback | bytes [33, 0, 3, 0, 0, 0, 63, 0, 0, 0, 0] | 8 | 9 | 8 |  |  |  |
| CS26 | Oblivion Remastered | sword 3-stage resistance | R2 | Feedback | bytes [33, 14, 0, 72, 2, 0, 0, 0, 0, 0, 0] | 1 | 3 | 2 |  |  |  |
| CS26 | Oblivion Remastered | sword 3-stage resistance | R2 | Feedback | bytes [33, 120, 0, 0, 36, 9, 0, 0, 0, 0, 0] | 3 | 6 | 3 |  |  |  |
| CS26 | Oblivion Remastered | sword 3-stage resistance | R2 | Feedback | bytes [33, 192, 3, 0, 0, 180, 45, 0, 0, 0, 0] | 6 | 9 | 6 |  |  |  |
| CS32 | Songs for a Hero (patrickdea | Sword attack, low fire charge | bound | Weapon | Weapon(3,5,max(1,s-2)) | 3 | 5 | 1 |  |  |  |
| CS32 | Songs for a Hero (patrickdea | Sword charging | bound | Feedback | Feedback(1+min(6,(charge-start)/9), s) | 1 | 9 | 3 |  |  |  |
| CS32 | Songs for a Hero (patrickdea | Sword full charge | bound | Vibration | Vibration(1,6,50) | 1 | 9 |  | 50 | 6 |  |

#### 3.10 Block (14 rows, 5 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | Shield (block) | L2 | Resistance | [0,1,0,0] | 0 | 9 | 1 |  |  |  |
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | Two-handed sword block | L2 | Resistance | [0,3,0,0] | 0 | 9 | 3 |  |  |  |
| CS05 | Skyrim SE/AE (DSXSkyrim-NG) | Two-handed axe/mace block | L2 | Resistance | [0,3,0,0] | 0 | 9 | 3 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Hand to hand block | L2 | Resistance | [0,1,0,0] | 0 | 9 | 1 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | 1H sword/dagger/axe/mace block | L2 | Resistance | [0,1,0,0] | 0 | 9 | 1 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | 2H sword/axe block | L2 | Resistance | [0,2,0,0] | 0 | 9 | 2 |  |  |  |
| CS08 | Zelda Twilight Princess PC p | Shield held, guarding | R2 | Feedback | trigger_feedback(1,s(6)) | 1 | 9 | 6 |  |  |  |
| CS08 | Zelda Twilight Princess PC p | Shield carried, not guarding | R2 | Feedback | trigger_feedback(1,s(2)) | 1 | 9 | 2 |  |  |  |
| CS26 | DOOM: The Dark Ages | Shield block | L2 | Weapon | bytes [37, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0] | 2 | 3 | 1 |  |  |  |
| CS26 | Oblivion Remastered | shield block (2 walls) | L2 | Weapon | bytes [37, 36, 0, 7, 0, 0, 0, 0, 0, 0, 0] | 2 | 5 | 8 |  |  |  |
| CS26 | Oblivion Remastered | shield block (2 walls) | L2 | Weapon | bytes [37, 128, 1, 7, 0, 0, 0, 0, 0, 0, 0] | 7 | 8 | 8 |  |  |  |
| CS32 | Songs for a Hero (patrickdea | Shield idle (carried) | L2/R2 (bound to Defend) | Feedback | Feedback(3, max(1,s/3)) | 3 | 9 | 1 |  |  |  |
| CS32 | Songs for a Hero (patrickdea | Shield up / raising | L2/R2 (bound) | Feedback | Feedback(4, max(1,s/2)) | 4 | 9 | 1 |  |  |  |
| CS32 | Songs for a Hero (patrickdea | Shield block impact shake | L2/R2 (bound) | Vibration | Vibration(3, max(2,s-2), 40) | 3 | 9 |  | 40 | 2 |  |

#### 3.11 Dry-fire or empty (12 rows, 7 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS02 | Dead Space (2023) | Empty clip (any weapon) | R2 | profile GameCube | Pulse raw 144,160,255 |  |  |  |  |  |  |
| CS03 | DOOM (2016) | (state with GameCube R2) | R2 | profile GameCube | Pulse raw 144,160,255 |  |  |  |  |  |  |
| CS04 | GTA V | Last round fired (recoil) | R2 | CustomRigid | DoTrigger_CustomRigid(R2,0,Lerp(2,255,accuracy),Lerp(32,255, |  |  |  |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Handguns empty magazine | R2 | click | {start 0, force 4} | 0 |  | 4 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Shotgun empty | R2 | click | {0,4} | 0 |  | 4 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Chainsaw empty | R2 | Weapon | {6,8,8} | 6 | 8 | 8 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Automatic rifle empty | R2 | Weapon | {6,8,8} | 6 | 8 | 8 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Submachine gun empty | R2 | Weapon | {6,8,4} | 6 | 8 | 4 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Shotgun empty | R2 | Weapon | {3,7,8} | 3 | 7 | 8 |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Pistol empty | R2 | Weapon | {4,8,8} | 4 | 8 | 8 |  |  |  |
| CS24 | MGSV Ground Zeroes (WujekFol | Weapon idle (empty clip) | R2 | Rigid_B raw | SetRightTrigger(Rigid_B,0..0) |  |  |  |  |  |  |
| CS26 | Indiana Jones and the Great  | gun empty | R2 | Weapon | bytes [37, 192, 0, 0, 0, 0, 0, 0, 0, 0, 0] | 6 | 7 | 1 |  |  |  |

#### 3.12 Reload (1 rows, 1 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS04 | GTA V | Reload / out of ammo | R2 | Bow | DoTrigger_Bow(R2,5,6,4,4) | 5 | 6 | 4 |  | 4 |  |

#### 3.13 Aim on L2 (59 rows, 15 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS01 | Control | Grip (pistol) | L2 | profile Choppy | Rigid_A raw 2,39,33,39,38,2 |  |  |  |  |  |  |
| CS01 | Control | Shatter (shotgun) | L2 | Rigid_A custom | raw 60,71,56,128,195,210,255 |  |  |  |  |  |  |
| CS01 | Control | Spin (SMG) | L2 | Rigid_A custom | raw 71,96,128,128,128,128,128 |  |  |  |  |  |  |
| CS01 | Control | Charge (rocket launcher) | L2 | Rigid | no params |  |  |  |  |  |  |
| CS02 | Dead Space (2023) | Plasma Cutter | L2 | profile Choppy | raw 2,39,33,39,38,2 |  |  |  |  |  |  |
| CS02 | Dead Space (2023) | Flamethrower | L2 | Rigid | no params |  |  |  |  |  |  |
| CS02 | Dead Space (2023) | Force Gun | L2 | profile Choppy | raw |  |  |  |  |  |  |
| CS02 | Dead Space (2023) | Line Gun | L2 | Rigid_A custom | raw 60,71,56,128,195,210,255 |  |  |  |  |  |  |
| CS03 | DOOM (2016) | pistol | L2 | Galloping | {3,9,1,2,30} | 3 | 9 |  | 30 |  |  |
| CS03 | DOOM (2016) | double_barrel | L2 | Rigid_A custom | raw 60,71,56,128,195,210,255 |  |  |  |  |  |  |
| CS03 | DOOM (2016) | chaingun | L2 | Vibration | {1,10,8} pos,amp,freq | 1 | 9 |  | 8 |  |  |
| CS03 | DOOM (2016) | chaingun_mod | L2 | SlopeFeedback | {0,5,1,8} | 0 | 5 | 8 |  |  |  |
| CS04 | GTA V | Aim/ready, non-minigun | L2 | Resistance | DoTrigger_Resistance(L2,Lerp(7,5,accuracy),Lerp(1,4,weaponDa | 7 | 9 | 4 |  |  |  |
| CS04 | Red Dead Redemption 2 | Fishing aiming | L2 | Resistance | DoTrigger_Resistance(L2,6,4) | 6 | 9 | 4 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Bow aim (draw hold) | L2 | Resistance | [0,2,0,0] | 0 | 9 | 2 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Gun aim (automatic/charging/hold/r | L2 | Resistance | [0,1,0,0] | 0 | 9 | 1 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Bolt action gun aim | L2 | Resistance | [0,2,0,0] | 0 | 9 | 2 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Staff aim | L2 | Resistance | [0,1,0,0] | 0 | 9 | 1 |  |  |  |
| CS06 | Fallout 4 (DSXFallout4) | Custom wood bow aim | L2 | Resistance | [0,2,0,0] | 0 | 9 | 2 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Handguns | L2 | resistance | {start 0, force 0} | 0 | 9 | 0 |  |  |  |
| CS07 | Resident Evil 2 Remake (REFr | Shotgun W-870 | L2 | resistance | {0,1} | 0 | 9 | 1 |  |  |  |
| CS08 | Zelda Twilight Princess PC p | Target lock-on | L2 | Feedback | trigger_feedback(3,s(5)) | 3 | 9 | 5 |  |  |  |
| CS23 | Escape from Tarkov / SPT (dv | Scope (ADS) | L2 | GameCube preset | instructionType gamecube |  |  |  |  |  |  |
| CS24 | MGSV Ground Zeroes (WujekFol | Reticle zoomed, firing off | R2 | Rigid_AB raw | SetRightTrigger(Rigid_AB,93,184,255,143,71) |  |  |  |  |  |  |
| CS26 | Days Gone | break (L2 resistance) | L2 | Feedback | bytes [33, 254, 3, 144, 36, 73, 18, 0, 0, 0, 0] | 1 | 9 | 3 |  |  |  |
| CS26 | Indiana Jones and the Great  | L2 resistance | L2 | Feedback | bytes [33, 128, 3, 0, 0, 96, 27, 0, 0, 0, 0] | 7 | 9 | 4 |  |  |  |
| CS26 | Returnal | L2 alt-fire wall | L2 | Weapon | bytes [37, 136, 0, 3, 0, 0, 0, 0, 0, 0, 0] | 3 | 7 | 4 |  |  |  |
| CS26 | The Last of Us Part I | L2 aim resistance | L2 | Feedback | bytes [33, 62, 0, 144, 148, 0, 0, 0, 0, 0, 0] | 1 | 5 | 3 |  |  |  |
| CS26 | (community effect: bow resis | bow L2 | L2 | Feedback | bytes [33, 252, 0, 128, 36, 73, 0, 0, 0, 0, 0] | 2 | 7 | 3 |  |  |  |
| CS26 | (community effect: bow resis | bow | ? | Feedback | bytes [33, 252, 0, 64, 146, 36, 0, 0, 0, 0, 0] | 2 | 7 | 2 |  |  |  |
| CS27 | The Callisto Protocol | profile Calisto_Protocol state 1/2 | L2 | Feedback | bytes [33, 60, 0, 192, 182, 1, 0, 0, 0, 0, 0] | 2 | 5 | 4 |  |  |  |
| CS27 | The Callisto Protocol | profile Calisto_Protocol state 2/2 | L2 | Feedback | bytes [33, 224, 1, 0, 0, 219, 6, 0, 0, 0, 0] | 5 | 8 | 7 |  |  |  |
| CS27 | Control | profile Control state 1/3 | L2 | Weapon | bytes [37, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0] | 2 | 3 | 1 |  |  |  |
| CS27 | Control | profile Control state 2/3 | L2 | Feedback | bytes [33, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0] | 9 | 9 | 1 |  |  |  |
| CS27 | Shadow of the Tomb Raider | profile Shadow_of_the_Tomb_Raider  | L2 | Feedback | bytes [33, 252, 0, 64, 146, 36, 0, 0, 0, 0, 0] | 2 | 7 | 2 |  |  |  |
| CS27 | Stray | profile Stray state 1/3 | L2 | Vibration | bytes [38, 14, 0, 32, 9, 0, 0, 0, 0, 100, 0] | 1 | 3 |  | 100 | 5 |  |
| CS27 | Stray | profile Stray state 3/3 | L2 | Vibration | bytes [38, 120, 0, 0, 254, 31, 0, 0, 0, 70, 0] | 3 | 6 |  | 70 | 8 |  |
| CS28 | Clair Obscur: Expedition 33 | Exploration | L2 | Feedback | {"mode": "feedback", "startPercent": 20, "forcePercent": 30} | 2 | 9 | 3 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Gustave | L2 | Feedback | {"mode": "feedback", "startPercent": 30, "forcePercent": 45} | 3 | 9 | 4 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Lune | L2 | Feedback | {"mode": "feedback", "startPercent": 30, "forcePercent": 45} | 3 | 9 | 4 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Maelle | L2 | Feedback | {"mode": "feedback", "startPercent": 30, "forcePercent": 45} | 3 | 9 | 4 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Sciel | L2 | Feedback | {"mode": "feedback", "startPercent": 30, "forcePercent": 45} | 3 | 9 | 4 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Verso | L2 | Feedback | {"mode": "feedback", "startPercent": 30, "forcePercent": 45} | 3 | 9 | 4 |  |  |  |
| CS28 | Clair Obscur: Expedition 33 | Monoco | L2 | Feedback | {"mode": "feedback", "startPercent": 30, "forcePercent": 45} | 3 | 9 | 4 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | Micer | L2 | Feedback | {"mode": "feedback", "startPercent": 40, "forcePercent": 55} | 4 | 9 | 5 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | Boomstick | L2 | SlopeFeedback | {"mode": "slope", "startPercent": 20, "endPercent": 90, "sta | 2 | 9 | 8 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | Devarnisher | L2 | Weapon | {"mode": "weapon", "startPercent": 30, "wallPercent": 70, "f | 3 | 7 | 6 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | James Gun | L2 | Vibration | {"mode": "vibration", "startPercent": 25, "forcePercent": 80 | 3 | 9 |  | 35 | 7 |  |
| CS28 | MOUSE: P.I. For Hire | Loose Cannon | L2 | SlopeFeedback | {"mode": "slope", "startPercent": 25, "endPercent": 95, "sta | 3 | 9 | 8 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | Kiss Kiss | L2 | Weapon | {"mode": "weapon", "startPercent": 30, "wallPercent": 65, "f | 3 | 7 | 8 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | Jar-Head | L2 | Vibration | {"mode": "vibration", "startPercent": 30, "forcePercent": 55 | 3 | 9 |  | 8 | 5 |  |
| CS28 | MOUSE: P.I. For Hire | Portable Freezer | L2 | Weapon | {"mode": "weapon", "startPercent": 30, "wallPercent": 70, "f | 3 | 7 | 6 |  |  |  |
| CS28 | MOUSE: P.I. For Hire | Hellrazor | L2 | Vibration | {"mode": "vibration", "startPercent": 20, "forcePercent": 55 | 2 | 9 |  | 25 | 5 |  |
| CS28 | NieR Replicant | base | L2 | MultiPositionFeedback | {"mode": "multi-feedback", "zones": [0, 0, 0, 0, 20, 30, 40, | 4 | 9 | 8 |  |  |  |
| CS28 | Stray | base | L2 | SlopeFeedback | {"mode": "slope", "startPercent": 20, "endPercent": 95, "sta | 2 | 9 | 6 |  |  |  |
| CS28 | (generic showcase) | base | L2 | MultiPositionFeedback | {"mode": "multi-feedback", "zones": [10, 25, 40, 55, 70, 85, | 0 | 9 | 7 |  |  |  |
| CS29 | Generic presets (marcoswferr | FPS tactical aim wall | L2 | Feedback | {2,5} | 2 | 9 | 5 |  |  |  |
| CS32 | Songs for a Hero (patrickdea | Crossbow aiming | bound | Feedback | Feedback(1,s) | 1 | 9 | 3 |  |  |  |
| CS33 | Crash Bandicoot N.Sane trilo | Rest L2 | L2 | Weapon | {Start 3, End 5, Strength 6} | 3 | 5 | 6 |  |  |  |

#### 3.14 Vehicles: throttle (31 rows, 17 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS04 | GTA V | Vehicle throttle (gear >0) | R2 | CustomRigid | raw start=Lerp(cfgStart 25,cfgEnd 175,gearPos),force=Lerp(17 |  |  |  |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Buggy (R2 throttle) | R2 | Feedback | {4,8} | 4 | 9 | 8 |  |  |  |
| CS11 | BeamNG.drive (Feche beam_dsx | Throttle rigidity by speed | R2 | CustomTriggerValue Rig | force2 lerp(10,40) at maxForceAt 150 km/h, force1 0 |  |  |  |  |  |  |
| CS11 | BeamNG.drive (Feche beam_dsx | Throttle wheel slip | R2 | Vibration | startPos 1, amplitude lerp(2,3), freq lerp(25,40) Hz | 1 | 9 |  | 40 | 3 |  |
| CS11 | BeamNG.drive (Feche beam_dsx | Throttle rev limiter | R2 | CustomTriggerValue Vib | freq lerp(180,220) Hz, force 1, timeOn 16 ms |  |  |  | 220 |  | 16 |
| CS11 | BeamNG.drive (Feche beam_dsx | Throttle redline (disabled by defa | R2 | CustomTriggerValue Vib | freq 255..50, vibrationForce 1, startAt 80 |  |  |  | 255 |  |  |
| CS12 | BeamNG.drive (faddix BeamNG_ | Wheelspin | R2 | AutomaticGun | start 0, strength clamp(slip,0,7), freq 30+floor(slip) | 0 | 9 | 7 | 30 |  |  |
| CS13 | Wreckfest 2 (WF2_DSX) | Traction control cut | R2 | AutomaticGun | {0, max(2,Scale(spin)) 2..7, freq 30} | 0 | 9 | 7 | 30 |  |  |
| CS13 | Wreckfest 2 (WF2_DSX) | Wheelspin | R2 | AutomaticGun | {0, Scale 1..7, freq 30} | 0 | 9 | 7 | 30 |  |  |
| CS13 | Wreckfest 2 (WF2_DSX) | Surface roughness | R2 | AutomaticGun | {0, Scale 1..7, freq SurfaceFrequency 35} | 0 | 9 | 7 | 35 |  |  |
| CS14 | Art of Rally (ArtOfRallyDSX) | Throttle with slip | R2 | Machine | {1,9, ampA 0, ampB lerp(clamp(round(rpmProgress*RpmEase5),3, | 1 | 9 |  | 32 |  |  |
| CS15 | Forza Horizon 6/5 (HorizonHa | Surface rumble (throttle/brake) | R2+L2 | Vibration (0x06 legacy | freq 10, amp 10; strip freq 25 amp 150 |  |  |  | 10 |  |  |
| CS15 | Forza Horizon 6/5 (HorizonHa | Throttle resistance | R2 | Feedback (0x21) | strength 0 -> 3 by acceleration (max_resistance 3) | 0 | 9 | 3 |  |  |  |
| CS15 | Forza Horizon 6/5 (HorizonHa | Throttle wheelspin | R2 | Vibration (0x06 legacy | freq 5..55, amp 255->175 raw |  |  |  | 55 |  |  |
| CS16 | Forza Horizon (Hamza Forza-H | Rev limiter buzz | R2 | Vibration (0x06) | freq 30, amp 12, hold 120 ms min on-time |  |  |  | 30 |  | 120 |
| CS16 | Forza Horizon (Hamza Forza-H | Wheelspin buzz (tarmac) | R2 | Vibration (0x06) | freq 130, amp 3 (dirt x2, gravel x3, water freq130 amp1) |  |  |  | 130 |  |  |
| CS16 | Forza Horizon (Hamza Forza-H | Throttle ramp | R2 | Rigid | force raw 1 -> 8 (0-255); deadzone 50 |  |  |  |  |  |  |
| CS17 | Forza/DiRT (RacingSense, for | Throttle default profile (Vibratio | R2 | Vibration (DSX) | VibrationModeStart 5, MinVib 5 MaxVib 55 Hz, MinStiffness 25 |  |  | 3 | 55 |  |  |
| CS18 | Forza (RacingDSX / ForzaDSX, | Throttle default profile | R2 | Vibration (DSX) | VibrationModeStart 5, MinVib 5 MaxVib 55, MinStiffness 255 ( |  |  |  | 55 |  |  |
| CS19 | Forza Motorsport/Horizon (pa | Throttle | R2 | Resistance (DSX) | MIN_THROTTLE_RESISTANCE 1, MAX 6 (0-7), accel limit 10 |  |  | 6 |  |  |  |
| CS20 | Forza Horizon (woodsi3 forza | Rev limiter | R2 | Vibration 0x06 | vibration(25, 60, 32) |  |  |  | 32 |  |  |
| CS20 | Forza Horizon (woodsi3 forza | Traction loss pulse | R2 | Vibration 0x06 | traction_pulse_amplitude 48, freq 26 |  |  |  | 26 |  |  |
| CS27 | Burnout Paradise | profile Burnout_Paradise state 1/1 | R2 | Feedback | bytes [33, 0, 3, 0, 0, 0, 45, 0, 0, 0, 0] | 8 | 9 | 6 |  |  |  |
| CS27 | Racing (generic two-stage R2 | profile Racing+Gyro_driving_two_st | R2 | Feedback | bytes [33, 0, 3, 0, 0, 0, 45, 0, 0, 0, 0] | 8 | 9 | 6 |  |  |  |
| CS29 | Generic presets (marcoswferr | Racing throttle | R2 | Feedback | {start_position 1, force 4} | 1 | 9 | 4 |  |  |  |
| CS30 | Euro/American Truck Simulato | Throttle idle (engine vibration) | R2 | Machine | [0,9,3,3,10,2] | 0 | 9 | 3 | 10 |  |  |
| CS30 | Euro/American Truck Simulato | Throttle <40 km/h | R2 | Resistance | {0, max(1,10-int(speed/3))} | 0 | 9 |  |  |  |  |
| CS30 | Euro/American Truck Simulato | Throttle >41 km/h | R2 | Resistance | {4,2} | 4 | 9 | 2 |  |  |  |
| CS31 | Rocket League (josealissonbr | Boost / R2 | R2 | CustomTriggerValue Vib | raw 10,190,15,0,0,0,0 |  |  |  | 15 |  |  |
| CS34 | CDL-BusDriver (tearncolour;  | Engine under load | R2 | Vibration | Vibration(1, 1+5*load -> 1..6, freq 24+70*drive step 4 = 24. | 1 | 9 |  | 94 | 6 |  |
| CS34 | CDL-BusDriver (tearncolour;  | Throttle spring | R2 | Resistance | Resistance(1, throttle>0.8 ? 4 : 2) | 1 | 9 | 4 |  |  |  |

#### 3.15 Vehicles: brake (18 rows, 14 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS04 | GTA V | Vehicle brake (gear >0) | L2 | CustomRigid | raw start=Lerp(25,175,brakeStart 0.4..1),force=Lerp(175,50,0 |  |  |  |  |  |  |
| CS10 | Dying Light 1 (WujekFoliarz  | Buggy (L2 brake/handbrake side) | L2 | Feedback | {3,4} | 3 | 9 | 4 |  |  |  |
| CS11 | BeamNG.drive (Feche beam_dsx | Brake rigidity by speed | L2 | CustomTriggerValue Rig | force2 lerp(0,40) at 150 km/h |  |  |  |  |  |  |
| CS11 | BeamNG.drive (Feche beam_dsx | Brake wheel missing / engine off | L2 | CustomTriggerValue Rig | force 0, maxForce 255 |  |  |  |  |  |  |
| CS12 | BeamNG.drive (faddix BeamNG_ | Brake idle, engine running | L2 | Resistance | TRIGGER_FORCE.RUNNING: start 0, force 1 | 0 | 9 | 1 |  |  |  |
| CS12 | BeamNG.drive (faddix BeamNG_ | Brake, engine not running | L2 | Resistance | TRIGGER_FORCE.NOT_RUNNING: start 0, force 8 | 0 | 9 | 8 |  |  |  |
| CS13 | Wreckfest 2 (WF2_DSX) | Base brake pedal, engine running | L2 | Resistance | {0, BrakeForceRunning=4} | 0 | 9 | 4 |  |  |  |
| CS13 | Wreckfest 2 (WF2_DSX) | Base brake pedal, engine off | L2 | Resistance | {0, BrakeForceEngineOff=8} | 0 | 9 | 8 |  |  |  |
| CS14 | Art of Rally (ArtOfRallyDSX) | Brake | L2 | Resistance | {start 0, force round((1-wheelSpeed/BrakeSpeedEase 100)*Brak | 0 | 9 | 6 |  |  |  |
| CS15 | Forza Horizon 6/5 (HorizonHa | Brake resistance | L2 | Feedback (0x21 multi-z | strength min 0 -> max 7 by brake; handbrake 8 | 0 | 9 | 7 |  |  |  |
| CS16 | Forza Horizon (Hamza Forza-H | Brake ramp | L2 | Rigid | force raw 18 baseline -> 80 max (0-255) |  |  |  |  |  |  |
| CS17 | Forza/DiRT (RacingSense, for | Brake default profile (Vibration m | L2 | Vibration (DSX) | VibrationStart 0, VibrationModeStart 16, MinVib 40 MaxVib 14 | 0 | 9 | 7 | 140 |  |  |
| CS18 | Forza (RacingDSX / ForzaDSX, | Brake default profile | L2 | Vibration (DSX) | VibrationStart 0, VibrationModeStart 30, MinVib 15 MaxVib 20 | 0 | 9 | 7 | 20 |  |  |
| CS19 | Forza Motorsport/Horizon (pa | Brake (low-grip choppy) | L2 | Vibration/Resistance ( | MAX_BRAKE_VIBRATION 35 Hz, MIN 3 Hz, BRAKE_VIBRATION_START 2 |  |  | 6 | 35 |  |  |
| CS20 | Forza Horizon (woodsi3 forza | Pedal forces | L2 | Rigid 0x01 | brake_base_force 26 -> brake_max_force 150; throttle 18 -> 1 |  |  |  |  |  |  |
| CS30 | Euro/American Truck Simulato | Brake pressed (>0.1) | L2 | Machine | [0,9,4,3,19,2] | 0 | 9 | 4 | 19 |  |  |
| CS34 | CDL-BusDriver (tearncolour;  | Parking brake | L2 | Weapon | Weapon(2,4,8) | 2 | 4 | 8 |  |  |  |
| CS34 | CDL-BusDriver (tearncolour;  | Brake pedal weight | L2 | Resistance | Resistance(1, 2+round(brake*5)) | 1 | 9 | 7 |  |  |  |

#### 3.16 Vehicles: ABS and slip (11 rows, 9 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS04 | GTA V | Vehicle blown tire | L2+R2 | VibrateResistanceAB (c | start=140-25*burstCount,force 255,range 144,ab 90/120/220,fr |  |  |  |  |  |  |
| CS11 | BeamNG.drive (Feche beam_dsx | Brake ABS active | L2 | Vibration | startPos=min(9,brakeRigidity/255*9+1), amp lerp(3,2), freq l | 1 | 9 |  | 40 | 3 |  |
| CS12 | BeamNG.drive (faddix BeamNG_ | ABS active (hasABS) | L2 | AutomaticGun | start 0, strength=absActive*7 (ABS_STRENGTH 7), freq ABS_FRE | 0 | 9 | 7 | 10 |  |  |
| CS12 | BeamNG.drive (faddix BeamNG_ | Slip (no ABS) left | L2 | AutomaticGun | start 0, strength clamp(slip*2,0,7), freq SLIP_FREQUENCY 30+ | 0 | 9 | 7 | 30 |  |  |
| CS13 | Wreckfest 2 (WF2_DSX) | ABS intervening | L2 | AutomaticGun | {0, force=clamp(round(brake*7),0,7), freq 10} | 0 | 9 | 7 | 10 |  |  |
| CS13 | Wreckfest 2 (WF2_DSX) | Wheel lock-up (slip) | L2 | AutomaticGun | {0, Scale(lockup)=1..7, freq 30} | 0 | 9 | 7 | 30 |  |  |
| CS15 | Forza Horizon 6/5 (HorizonHa | ABS | L2 | Pulse_AB wall (0x26) | abs_wall_zones 3 held at 8, lower zones vibrate; freq lerp(1 | 6 | 9 | 8 | 40 |  |  |
| CS16 | Forza Horizon (Hamza Forza-H | ABS rumble | L2 | Vibration (0x06) | abs_freq 10, abs_amp 20 |  |  |  | 10 |  |  |
| CS20 | Forza Horizon (woodsi3 forza | ABS | L2 | Vibration 0x06 | vibration(position 35, amplitude 42, frequency 22) |  |  |  | 22 |  |  |
| CS29 | Generic presets (marcoswferr | Racing ABS brake | L2 | Vibration | {position 4, amplitude 8, frequency 25} | 4 | 9 |  | 25 | 8 |  |
| CS34 | CDL-BusDriver (tearncolour;  | Hard-stop ABS pulses | L2 | Vibration | Vibration(1, amp 2..7 by decel, 16 Hz), hold 0.15 s | 1 | 9 |  | 16 | 7 | 150 |

#### 3.17 Vehicles: gear shift (5 rows, 5 sources)

| Src | Game or tool | Action | Trig | Effect | Params as in source | Start | End | Str | Hz | Amp | Kick ms |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CS11 | BeamNG.drive (Feche beam_dsx | Throttle upshift kick | R2 | CustomTriggerValue Vib | freq maxHz 120, force 200, timeOn 32 ms |  |  |  | 120 |  | 32 |
| CS15 | Forza Horizon 6/5 (HorizonHa | Gear change burst (R2 and L2) | R2+L2 | Vibration (0x06 legacy | GearSettings freq 20, amp 100, duration_ms 60 |  |  |  | 20 |  | 60 |
| CS16 | Forza Horizon (Hamza Forza-H | Gear shift thump | R2+L2 | Vibration (0x06) | freq 10, amp 255, duration 100 ms |  |  |  | 10 |  | 100 |
| CS20 | Forza Horizon (woodsi3 forza | Gear kick (upshift) | R2 | Vibration 0x06 | vibration(20, 90, 14), gear_kick_duration_ms 90 |  |  |  | 14 |  | 90 |
| CS34 | CDL-BusDriver (tearncolour;  | Gear shift buzz | R2 | Vibration | Vibration(3, 4, 40), kShiftPulse 0.18 s | 3 | 9 |  | 40 | 4 | 180 |
## 4. Design craft: principles, evidence and rating

Rating: **strong** = several independent sources, at least one primary, no conflict. **moderate** = more than one source or consistent practice, or one good primary source. **weak** = one source, adjacent evidence, or my judgement. Nothing here is a developer's tuning guideline: none is published (section 6). "[inf]" marks inference of mine.

### 4.1 Placing the break relative to the game's actuation point (strong, specifics unmeasured)

- Principle: the felt break must be where the game registers the shot, or the click lies. Evidence: XInput's conventional trigger threshold is 30 of 255 [K-B1]; a bench Weapon over zones 4 to 7 fired at about 228 [M6, HW6]; Sony's patent defines the "fired" state as persisting until the trigger returns to the low zones [HW3]; DSX exposes a TriggerThreshold (0 to 255) to say when the emulated trigger reports pressed [HW16]; Bungie advises a medium or short R2 stop because most weapons fire before full travel [CR21]; an emulator bridge treats Bows shorter than four zones as gun clicks and games send exactly those (Gears of War E-Day and Battlefield 6 packets: Bow, zones 0 to 3, strength 2, snap 8) [HW9].
- For this game: the first play test showed the PC game fires at a small analog value before the click. The mod's hold-off (report the press only after the release zone) is the right idea, and the controller's own status nibble (2 = snapped) gives the signal without a threshold guess, if it holds on our pad [inf; layout single-source]. Alternative design: lower the break to match the game's fire value (zone 1 to 2). Weapon cannot start below zone 2 (Sony header), so a game that fires at raw 30 (zone 1) cannot be matched by a Weapon; hold-off is the only way [inf from Sony ranges plus fit].
- Where mods and shipped games put the break: native captures zones 2 to 3 (DOOM The Dark Ages), 3 to 6 (Rift Apart), 6 to 7 for light "late" walls (Returnal, Indiana Jones empty); hand-built mods 0 to 4 [CS26, CS01 to CS25].

### 4.2 Making the effect coincide with the shot (moderate)

- Audio-haptic simultaneity windows: about minus 26 to plus 51 ms (finger shaker, three experiments with similar windows) [CR8]; detection means 88 ms audio-first and 123 ms haptic-first, with one fifth of subjects noticing about 50 to 65 ms (steering wheel, different task) [CR7]; audio leading is the less tolerated direction in both [CR7]. Haptic response under 30 to 50 ms feels instantaneous (touchscreen studies) [CR30, CR35]. None tested triggers.
- Working target [inf]: trigger break and kick within about 30 ms of the game's gunshot sound. The mod cannot see the game's audio, but it can time the kick from the fired state, and our transport (USB about 30 ms round trip in one hobbyist measurement) alone uses up that window, so measure (section 5).

### 4.3 Per-shot kicks for semi-autos (moderate)

- Kick = swap to a short Vibration, then restore the base effect; there is no layering [V2, V23, HW1 comments]. Lengths in native captures 11 to 51 ms, in mods 11 to 100 ms (section 3).
- A fingertip needs about 30 ms (median 25 to 30 across 40 to 590 Hz, n = 35, different actuator) to feel a burst as vibration rather than a pulse [CR12]. So a kick of about 35 to 50 ms reads as a short buzz and one under about 25 ms reads as a tap [inf]; both are legitimate designs; choose per weapon.
- Re-arm: a Weapon snap is consumed when pushed through; one tool had to send an Off cycle before resending to feel it again [HW8, single]. Test on our pad whether resending the same Weapon packet re-arms it (section 5, test C).
- Frequency byte caveats: coarse above about 36 (single source, unverified) [V24]; DSX's author advises 40 or less for sustained effects [V9]; mods use 30 to 76 for kicks.

### 4.4 Automatic weapons at different fire rates (weak: unsupported above about 10 shots a second)

- Studio statement: Obsidian's Spacer's Choice automatics give a pulse-like kickback per round [GP8]. Cold War: SMG trigger "rattle" can disturb aim [CR31]. Sony: Hitman 3 automatics simulate recoil on every bullet [FP:S33].
- Arithmetic of mine: a fire rate of RPM / 60 shots a second, so 600 RPM is 10 Hz and 900 RPM is 15 Hz; a 35 ms kick plus a restore leaves a 65 ms gap at 10 Hz and a 31 ms gap at 15 Hz.
- No source answers where discrete pulses fuse into a buzz, or what the arm can follow: the mechanism's bandwidth is unmeasured, the fingertip fusion study covers single bursts, and the eLife paper that might bear on repetition failed to load [CR12]. Mods avoid the problem by running a continuous Vibration for the whole burst (Frequency median 14 Hz, amplitude median 6, n = 24 and 17) [section 3]. The reverse-engineering note that the arm needs 5 to 7 increments of reversal [H23, single] suggests very fast alternation will be blunted [inf].
- Recommendation (weak): per-shot kicks while the interval is about 100 ms or more; continuous vibration above that; confirm the switch point by feel on hardware (test E).

### 4.5 Charge weapons (moderate)

- Design pattern from primary sources: vibration or resistance that builds over the charge, a clear "ready" cue, and a kick on release. Ghost Ship's charge-up vibration builds and kicks on release [CR32]; Doom Eternal's Ballista charge ticks are felt as trigger vibration [FP:S25]; Returnal's alt-fire uses a half pull plus a distinct pulse when recharged [CR1]; Rift Apart's Negatron Collider charges on half pull and fires on full [FP:S5]; Astro's sponge power-up uses resistance that decays as you squeeze [GP19]. Native captures: Pragmata charge blaster = Weapon 2 to 4 strength 1 plus Feedback zones 1 to 9 strength 3 [CS26].
- Slope and multi-position Feedback build ramps; Galloping is unofficial and cannot be relied on [V1, V16].

### 4.6 Two-stage triggers (strong)

- Returnal (half pull focuses aim and clicks, full pull fires alt-fire) [CR1]; Rift Apart (half pull one barrel, full pull both; Burst Pistol first stage slower and accurate) [CR25, FP:S7]; Hitman 3 sniper (tension point, then Focus, then click) [FP:S33]; Call of Duty Vanguard describes four stages of take-up, break, over-travel, reset [FP:S4]. Native capture of a two-wall sequence: Oblivion Remastered shield (Weapon zones 2 to 5 then 7 to 8, strength 8) [CS26]. This is the one design with repeated primary support, and it maps to L2 (aim then secondary) more than R2 in this game.

### 4.7 Changing effects while the trigger is held (moderate, tool-author observations)

- The arm holds the last command; there is no layering; swap and restore with your own hysteresis (Nielk1's recommended technique, 2025 comments) [HW2]. Games that set and clear an effect about 16 times a second can cut a snap, so hold a clear for about 100 ms [K-E5]. SDL coalesces pending reports and the latest wins [R21]. Tools suppress identical resends, which is why an Off cycle was needed to re-arm a Weapon [HW8].
- A tool arms the next stage about 12 raw counts ahead of the finger (a third of a zone by the fit) so the new region is click-free [HW8, single].
- Mechanism lag [single]: the arm steps back at about one zone per 10 ms on release [HW6]; resistance engages over "about 30 steps" [H23].

### 4.8 Combining trigger, haptics and audio (moderate)

- Housemarque's three goals (immersion, communication, power) and its pairing of a trigger pulse with audio and visual cues to build a conditioned response [CR1]; Microsoft Design: match timing and intensity with audio, aim under 50 ms, give users control [CR35]; Meta: frequent events subtle, rare events strong, leave pauses [CR37]. The checkpoint's haptics research file (`docs/research/haptics.md`) holds the game-side haptic and audio plan; one rule from it that matters here is that one event should have one timing source [inf].

### 4.9 State feedback: when less resistance is the right signal (moderate)

- Empty: Deathloop's trigger goes limp [FP:S2]; Resident Evil Village pre-release statement similar [FP:S30]; Horizon's bow loses tension when out of ammo [FP:S31]; native empties are a late, light wall (Indiana Jones empty: Weapon 6 to 7 strength 1; Returnal zones 6 to 7 strength 1) [CS26]. Conflict: the corpus shows mods making empty a strong early wall (dry-fire median start 5, end 8, strength 6) while natives make it light.
- Jam: Deathloop's R2 locks partway before the animation shows it, then clearing gives a strike [CR18, CR24]. Overheat or recharge: Returnal ready pulse [CR1]; NBA 2K21's resistance rises as energy drains [CR5]; Gran Turismo's ABS is a rhythmic catch and release and resistance is cancelled at lock-up [CR22].
- Rule [inf]: use less or zero resistance for "nothing left to give", more for "you are fighting something"; a state change should be a change in kind (limp, lock, pulse), not only a change in strength, because strength steps are hard to tell apart (4.11).

### 4.10 Left-trigger design (moderate)

- L2 is held for long periods, so it carries the fatigue risk of constant resistance: Cyberpunk, CoD and Returnal use light weight or a two-stage; native Days Gone, TLOU and Indiana Jones L2 resistance is Feedback strength 3 to 4 starting at zones 1 to 7 [CS26]; the corpus aim-on-L2 median is start 2.5, strength 4 (n = 41), range 0 to 8.
- Bungie suggests an L2 input range of 0 to 70 for quicker aiming [CR21], which is an input-scaling choice, not an effect.
- The shipped game data sets nothing on L2; the mod should treat any L2 effect as an optional extra, off by default [inf].

### 4.11 Fatigue management (weak to moderate)

- Complaints cluster on sustained multiplayer firing: Kotaku (Cold War, about an hour) [CR26]; PushSquare readers [CR19, anecdote]; RE4's heavier guns praised as "not overbearing" while Rift Apart's repeated heavy pulls were called painful [CR20]. The only controller strain study (n = 10, face and side buttons, not triggers) estimates 11,734 to 19,926 button strikes per 73 minutes [CR11]. No study measures adaptive-trigger fatigue.
- Force discrimination is poor: Weber fractions about 5 to 10 percent above 0.5 N and larger below [K-C4]; one trigger-spring study had 7 of 21 at chance for a 100 percent step [K-C1]. A reviewer-style search summary gives about 7 percent for finger force; the page was not readable [Pang 1991 via search summary only; not read].
- Design implications [inf]: per-shot force times shot count is the load, so use the lightest effect that still gives a clear break on sustained triggers (R2 full-auto, melee); space strength settings widely (for example 2, 4, 6, 8 rather than 1 to 8); reserve strength 7 to 8 for rare weapons or events. Housemarque and Meta say the same in words [CR1, CR37].

### 4.12 Accessibility (strong)

- Sony: Trigger Effect Intensity (Strong standard, Medium, Weak, Off) is presented as an accessibility setting; the accessibility tag is "Playable without Adaptive Trigger Effect" [GP24, GP25]; assist controllers switch adaptive triggers off [CR38]. AbleGamers warned of fatigue and injury and asked for an off switch [CR34]. Xbox guidelines 107 (input alternatives) and 110 (haptics optional) are relevant but only their titles were read [CR13]. Edge stop sliders disable effects at medium and short [FP:S61].
- Design implications: ship an effect intensity scale and a master off in the mod; never carry essential information only in the trigger; offer hold or toggle alternatives for any "hold half pull" mechanic (Rift Apart does) [FP:S5].
- Platform scaling is not measured. System Trigger Effect Intensity may use the power-reduction field (12.5 percent steps) but nobody verified that [GP40].

### 4.13 Hardware quirks that constrain design (moderate)

- Never scale a non-zero strength to 0 [R19, G9, HW22]. Vibration clicks at near-zero force, so engage it only past a small pedal threshold [R3]. A vibration at zone 0 runs at rest (4.3 and section 1.5) [HW22]. Zones and travel are device-dependent (patent) so tune ratios and calibrate per unit [HW3]. Bluetooth and USB differ on strength according to opposite user reports, so tune over USB [H33].

## 5. Measurement and a tuning procedure (one tester, `ow2ds_tool trigger-cal`)

**What the evidence base gives us.** No published actuation, latency or position-versus-time data exists with effects on versus off [CR16, CR39, CR40]. The claims in circulation are unsupported: a blog's "micro-delays" with no method [CR16], and a Bluetooth 0.98 ms versus USB 3.74 ms table with no sample count and an implausible conclusion [CR39]; DS4Windows documents about 3 ms typical for DualSense input delay [CR40]. The existing notes hold one hobbyist's roughly 30 ms host round trip [K-E2]. So everything below is a procedure of mine, built on three facts from sources: the input report echoes the host timestamp and carries a per-trigger status and zone nibble [HW6, HW7, M6]; the zone nibble follows the finger once the finger pushes the arm [HW6]; and our tool can apply any effect and print the live position (`trigger-cal`). The procedure is a proposal and is not itself validated. One tester gives repeatability and that tester's own thresholds, not a population result; say so in every result.

**Setup.** USB only (Bluetooth strength reports conflict [H33]). Same controller for every test; record its serial and, if it is an Edge, that the stops are at long. Warm up with five minutes of pulling. Log to CSV: host time, raw R2 (0 to 255), the low nibble (zone), the high nibble (status), effect sent. Pull at a slow steady rate by metronome (about 2 seconds for full travel) and also at a normal fast rate.

**Test A: zone calibration (settles the zone-to-travel question).** Send Feedback at position 0, strength 1, pull slowly and release slowly, ten times. Report, per zone transition, the raw value at which the low nibble changes on the way in and on the way out, with mean and spread. Compare with the single published fit (zone start about 36 x zone - 25) and the emulators' 25.5 per zone. Output: a table of ten zone boundaries for this pad, plus the hysteresis between in and out.

**Test B: where a Weapon breaks.** For the game's own Weapon (start 4, end 6, strength 4) and for 2 to 3, 3 to 5, 4 to 7 and 5 to 7, log raw at status 0 to 1 (wall begins) and 1 to 2 (snap) over ten pulls each; then release past the start and confirm re-arm. Compare with the predicted wall of about raw 119 to 191 for 4 to 6 (my arithmetic from the fit, section 0.1). Also resend the identical Weapon packet while the finger is held past the end zone and record whether the wall returns (answers 4.3 and the automatic-weapon state machine in section 7).

**Test C: the game's fire value.** In the running game, with trigger-cal logging raw values and the mod's hold-off disabled, find the raw value at which the shot actually fires (muzzle flash frame or sound), ten shots, and the raw value at which semi-auto re-arms. This is the number the break has to match. The first play test already says it is a small analog threshold; this measures it.

**Test D: strength ladder (discrimination).** For Weapon at the game's start and end, strengths 1 to 8: blind paired comparison (a script randomises order; tester's eyes closed or the screen hidden), 20 trials per adjacent pair, proportion correct. Keep as separate player-facing settings only those that are distinguishable at 80 percent or better (the bar is my choice; the literature suggests 5 to 10 percent Weber fractions and many users at chance for coarse steps, 4.11). Also find the weakest strength at which the break is detected 19 of 20 times, and the strongest at which a ten-minute session is comfortable.

**Test E: kick and vibration thresholds.** Vibration at position 1 to 4 (avoid zone 0 because of rest buzzing), amplitude 5, frequency byte in 10, 20, 30, 40, 60, 100, durations 15, 25, 35, 50, 75, 100 ms. For each, the tester labels "tap", "short buzz" or "buzz" and rates strength 0 to 10. Then trains of kicks at 5, 8, 10, 12 and 15 per second at fixed settings, labelled "separate pulses", "flutter" or "continuous". This gives our own switch point for 4.4. Record noise (a phone microphone at one metre is enough for relative comparison).

**Test F: latency.** Software part: time from writing an effect to the status or zone nibble changing in the input report, using the echoed host timestamp to avoid clock error. Physical part: a 240 fps phone camera on the pad while the tester presses to a fixed raw value with the log on screen, or a contact microphone on the trigger. Compare Off versus Weapon versus Feedback to see whether an effect adds delay. Medians and 95th percentile over 50 events. There is no published baseline to compare with.

**Test G: fatigue.** Five minutes of tap-fire and five of held auto-fire at the candidate strengths, hand comfort 0 to 10 before and after, on separate days, same game scene. N = 1; use only to rank our own settings.

**Sign-off for a setting** (my proposal): break detected 19 of 20 blind; break coincides with the logged fire value within one zone (Test B versus C); kick lands within about 30 ms of the shot on the camera test; comfort at most 3 of 10 after five minutes; player-facing strength levels are those that passed Test D.

## 6. Answers on the first pass's gaps

| Gap | Answer | Evidence | Rating |
|---|---|---|---|
| Outer Worlds 2 PS5 per-weapon trigger behaviour | Still not described by any source. The PlayStation Store feature line says only "Vibration function supported" (it does not say "trigger effect supported", unlike Avowed, Battlefield 6, the recent Call of Dutys and Far Cry 6) yet the accessibility block lists "Playable without Adaptive Trigger Effect". One community guide says the toggle exists and is off by default. Five more PS5 reviews and the patch notes (day one to 1.1.0.0, plus the Fextralife list) do not mention triggers; patch 1.1.0.0 says L2 and R2 cannot be rebound on PS5. Our own extracted game data shows PS5 trigger profiles exist (Weapon on every gun, Feedback on melee), so the game is authored for them. | [GP1 to GP6] | Mixed, mostly negative |
| Avowed PS5 | The Sony store lists "trigger effect supported". TechRadar says Obsidian "fully" used triggers and haptics for melee strikes and spells; Playfront says fire spells and bow shots feel physically distinct; Spawning Point calls it "functional but unremarkable" with bow resistance. The first PS5 build lacked haptics. No numbers anywhere. | [GP10 to GP14] | B to C |
| Obsidian's own weapon-class design | The Outer Worlds: Spacer's Choice (PS5, 2023): flamethrower gets linear pressure, automatic weapons a pulse-like kickback per round, single-shot weapons squeeze then release. A reviewer says triggers were used well for shock cannons, plasma rifles, machine guns. | [GP8, GP9] | A for the first, B to C for the second |
| Astro Bot GDC 2025 "Feel the World" | Only the GDC Vault abstract is readable (speaker Masayuki Yamada; data-driven feedback, custom tools, waveforms). No slides, transcript or video. Doucet interviews give design patterns (sponge power-up: resistance decays as you squeeze; a dedicated 3 to 4 person "DualSense 2.0" team; trigger-driven boxing-glove arms; Monkey Suit weaker handholds need lighter pull; thruster force scales with pressure). Team Asobi met the hardware team weekly for about two years. | [GP16 to GP23, CR2, CR27, CR29] | A for the abstract; no trigger-parameter content |
| Sony public developer statements | None on design guidance; PlayStation Partners documents are developer-login only and no quoted copy was found. Public Sony statements are accessibility ones (intensity setting, tags, assist controller, Edge stops). Patents (climbing, bow draw example) say nothing about fatigue. | [GP24 to GP29] | A for what exists |
| Wear data | No failure rate, no study, no link from effect strength to failure. Evidence: December 2020 snapped or dislodged R2 spring reports (ResetEra, HotHardware "hard to tell how widespread", BGR), iFixit teardown (adaptive part is a worm gear and motor on a plain spring trigger that still works if it fails; iFixit sells a replacement), a poll thread where some players keep effects on Weak or Off for durability and RSI fears. | [GP30 to GP38] | C to B |
| Trigger Effect Intensity levels | No measurement. Four levels (Strong standard, Medium, Weak, Off); players on the DualSense microphone may default to Weak (one 2020 source). A 12.5 percent per step power-reduction field exists in the output report; its link to the system menu is unverified inference. Microsoft says strengths are not calibrated force. | [GP39 to GP43, HW1 to HW8] | D to C |
| Modern Warfare III, Warzone, BO6, BO7, BF6 | Sony store pages list trigger effect support for each; Activision says adaptive triggers create the feeling of pressure in varying degrees; the single in-game setting is "Trigger Effect" on or off; three outlets recommend turning it off for multiplayer, none measured anything; BF6 page says feedback varies by weapon and the beta had no in-game switch. Per-weapon behaviour: not readable. Destiny 2 has the tag but no feature line; Apex trigger support reportedly arrived in Season 20 (February 2024, one source); Far Cry 6's page says trigger effect required. | [GP44 to GP54] | A for page text, D for forum claims |
| Latency or actuation data with effects on | None exists (section 5). | [CR16, CR39, CR40] | negative result |
| Cyberpunk 2077, Elden Ring, Halo and other mod values | Cyberpunk, Control (Nexus version), RDR2 2.0, Skyrim, Fallout 4 and Tomb Raider mods live on Nexus Mods without public source and were not fetched. No open-source parameter tables found for Elden Ring, Hogwarts Legacy, Deep Rock Galactic, Subnautica, Starfield, Halo, Monster Hunter, Sekiro, Watch Dogs or emulator integrations. One GitHub search pass hit the rate limit, so absence is not proven. | corpus notes | negative result |

## 7. Worked proposal for The Outer Worlds 2

**Everything here is a starting point to be tuned on hardware with the section 5 procedure.** No parameter below was tested on our pad. Parameters are in Sony scale (zones 0 to 9, strength and amplitude 1 to 8, frequency in Hz or the frequency byte).

### 7.1 What the game's data says, and what it implies

- Every gun (Automatic, SemiAutomatic, Burst, Charge, BurstCharge): Sony Weapon, start zone 4, end zone 6, strength 4, right trigger. One named weapon: the same Weapon at strength 8. Melee: Feedback at position 4, strength 2. Nothing on L2. The profiles carry unused vibration values (position 4, amplitude 5, frequency 40).
- On the single zone-to-raw fit (section 1.2; unverified on our pad), the wall for 4 to 6 spans about raw 119 to 191, a stroke of about 72 counts (28 percent of travel), and the snap comes on entering zone 6. That is later and longer than the commonest native PS5 gun wall (zones 2 to 3, strength 1 to 5 [CS26]) at a similar mild strength. The shipped design is therefore "a soft, late click", consistent with a studio that wants a click on every gun without tiring the finger (my inference; nothing says why).
- The studio's own stated pattern for automatics is a per-round pulse [GP8]; the unused vibration values fit that (position 4 is the same start as the wall, so a buzz would begin where the wall begins; inference). The PS5 store line not claiming trigger effects [GP1] is a caution that the shipped feel may be weaker than the data suggest.
- Keep from the game: the Weapon 4/6/4 click on every gun, the strength-8 weapon (the studio's heavy), the soft melee Feedback 4/2, and nothing on L2 by default. Everything else is an addition and each addition should be switchable.

### 7.2 Mod mechanics that every mode shares

| Mechanic | Starting point | Reason |
|---|---|---|
| Hold-off | Report the press to the game only after the Weapon status reads "snapped" (status 2), or when raw passes the calibrated end-zone boundary if the nibble is unreliable | Click and shot coincide (4.1, 4.2); the status nibble is the controller's own notion of fired, single-source layout |
| Re-arm | Restore the base Weapon when the zone nibble falls below the start zone, with one zone of hysteresis | Weapon re-arms only below its start (Sony); gist comments recommend hysteresis [HW2] |
| Intensity scale | Player setting 0 to 100 percent; strength = max(1, rounded value); 0 percent sends Off; a global Off | Accessibility norm (4.12); never round a non-zero strength to 0 [R19, G9] |
| Strength steps offered | Whatever passes Test D; until then 2, 4, 6, 8 | Weber fractions and the 7 of 21 at chance result (4.11) |
| Kick implementation | Swap to Vibration, then restore; never layer | No layering [HW2, V2] |
| Vibration start zone | At least 1; the profile's 4 is fine | Zone 0 buzzes at rest [HW22] |
| Fatigue guard | Cap sustained R2 effects at strength 4 by default; strength 8 only on the one named weapon | Per-shot force times shot count (4.11); Housemarque restraint rule [CR1] |

### 7.3 Per fire mode

| Mode | Keep from game | Add dynamically | Starting parameters | Reasoning and evidence | What to feel for |
|---|---|---|---|---|---|
| SemiAutomatic | Weapon 4, 6, strength 4 | Optional short kick after the snap | Vibration position 4, amplitude 5, frequency 40, 35 ms, then restore base on release below zone 4 | Native single-shot walls are followed by 11 to 51 ms bursts [CS26]; mods 11 to 100 ms; 30 ms needed to feel a buzz [CR12]; amplitude and frequency from the profiles' unused values | The break and the shot sound coincide; the kick is a short thump, not a rattle; the wall is detected blind (Test D); the finger does not tire in 5 minutes of tapping |
| Automatic, fire interval at least about 100 ms (600 RPM or less) | Weapon 4, 6, 4 for the first shot | Per-shot kick while the trigger is held past the snap | Same kick as semi-auto, one per game shot, 35 ms; between kicks send Off (re-arm on release); amplitude 5, frequency 40 | Obsidian's "pulse per round" [GP8]; per-shot is also the Hitman 3 pattern [FP:S33] | Each shot a separate tap; no smearing; cadence equals the game's |
| Automatic, faster than about 10 shots a second | Weapon 4, 6, 4 | One continuous Vibration for the burst instead of per-shot kicks | Position 4, amplitude 3, frequency 30, until release; stop when the game stops firing | No source for the pulse-to-buzz switch (4.4); mods run continuous vibration (median 14 Hz, amplitude 6 across n = 24 and 17); lower amplitude than the 5 of the profile to limit fatigue and rattle [CR31] | Continuous texture without a rattle that disturbs aim; no buzz after release; Test E sets the real switch rate |
| Burst | Weapon 4, 6, 4 | One kick per round of the burst | 25 to 30 ms each, amplitude 5, frequency 40, timed to the game's burst interval; the last round a 35 ms kick | No source specific to burst; Rift Apart's Burst Pistol uses two stages [FP:S7], a different design; derived from the automatic and semi-auto rows (weak) | Three distinct taps, not a smear; if smeared, drop to one kick at the start of the burst |
| Charge | Weapon 4, 6, 4 as the press | While held after the snap, a rising vibration; a release kick when it fires | Vibration position 4, amplitude ramping 2 to 6 over the game's charge time, frequency 30; at full charge one 35 ms pulse at amplitude 8 (or a change of frequency to 60); release kick amplitude 7, frequency 40, 50 ms | Builds over the charge, ready cue, kick on release [CR32, FP:S25, CR1]; shotgun and heavy kicks 34 to 83 ms [corpus] | The ramp is felt and not buzzy; the full-charge cue is unmistakable; no residual vibration after release |
| BurstCharge | as Charge | Charge ramp then burst kicks | Charge ramp as above; on release one kick per round as Burst | Combination of the two rows above (weak, no source) | The charge reads separately from the burst |
| Heavy named weapon | Weapon 4, 6, strength 8 | Same kick as its class, amplitude 7, 50 ms | Keep strength 8 as the game states, subject to the intensity scale | The studio's designation of a heavy; shotgun and heavy rows in the corpus have median strength 8 and 6.5 | A distinct, heavier break than the others, still passable for 10 minutes |
| Melee, light | Feedback position 4, strength 2 | Nothing; optional hit-confirm | If the game exposes a hit signal: Vibration position 4, amplitude 4, frequency 40, 30 ms | Melee is repeated, so leave it mild (4.11); native swords are graded ramps (Oblivion Remastered, strength 2 to 6 across three stages) [CS26]; mods median strength 3.5 | Resistance adds weight without slowing the swing; no fatigue |
| Melee, heavy (held) | Feedback 4, 2 | Ramp while the swing is held | Slope or multi-position Feedback from position 4: strength 2 rising to 5 at the end of travel | Ramps for draw and heavy attacks [CS26, GP19]; reserve stronger values for rare events (4.11) | The ramp signals "winding up"; releases cleanly |
| Block | none in game | none | not applicable to the game's data; if the game uses L2 or R2 to block, treat as Aim on L2 | Native shield blocks use Weapon 2 to 3 strength 1 (DOOM The Dark Ages) or two Weapon walls strength 8 (Oblivion Remastered) [CS26]; mods median strength 2 | n/a |
| Aim on L2 | nothing | Off by default; optional light weight | Feedback position 3, strength 1; strength 2 maximum; or leave off | Natives L2 aim is Feedback strength 3 to 4 [CS26]; mods median strength 4; L2 is held, so fatigue dominates (4.10); Bungie's L2 range 0 to 70 is an input mapping, test separately [CR21] | No perceptible fatigue over 10 minutes of aiming; aim speed unchanged |
| Empty, jam, overheat | nothing | Only if the mod can read the game state | Empty: Weapon position 6 to 7, strength 1 (late light wall); jam: Feedback strength 8 for about 300 ms, untested | Natives use a late light wall for empty [CS26]; Deathloop makes it limp and jams lock [FP:S2, CR18]; the jam duration is my guess, no source | The state is recognisable without looking; the empty click is clearly different from a live shot |
| Reload | nothing | nothing | no value | One corpus row (GTA V Bow 5, 6, 4, 4); nobody models reload in data | n/a |

### 7.4 Tuning order for the first session
1. Test A and B on our pad: calibrate the ten zones and confirm the predicted wall for 4 to 6.
2. Test C: log the game's fire value; confirm that hold-off makes break and shot coincide.
3. Semi-auto kick: Test E durations 25 to 50 ms at amplitude 5 and frequency 40; pick the length that feels like a thump, not a tap.
4. Automatic: find the fire rate where per-shot kicks smear (Test E trains), set the switch to continuous there.
5. Charge and melee ramps; then L2 and state cues.
6. Test D to fix player-facing levels; test G fatigue; write the intensity scale from those results.

## 8. Conflicts and unverified items

### 8.1 Conflicts between sources

| Item | Side A | Side B | Resolution or status |
|---|---|---|---|
| Zone spacing | About 36 counts per zone, line through two bench points (zone starts 11 to 299), one real pad [HW6] | 25.5 per zone linear (VIIPER, ApexSenseBridge, DS5 Dongle Studio, RacingSense formulas, no measurement) [HW8 to HW10, HW23]; about 32 per zone (reverse-engineering note, unverified) [V24] | Measured beats assumed, but two points cannot establish linearity; patent says per-device [HW3]. Resolve with Test A |
| Zone nibble content | Follows the finger once pushed; idle 9 [HW6] | Constant 9 (VIIPER) or start zone (ApexSenseBridge) [HW9, HW10] | Real-pad measurement preferred; emulators are not evidence |
| Weapon minimum start | 2 (Sony header, gist, dualsensectl, DSX mod doc, DualSenseY) | 0 to 7 (DSX 1.4.9 text README) | Older DSX docs loose; use 2 |
| Bow zero values and start 0 | gist docs 0 to 8 but code treats 0 as Off; DSX 0 to 8 | dualsensectl requires 1 to 8 and start above 0 | Avoid zeros |
| Machine start 0 and period units | gist and DSX allow 0; period in tenths of a second (gist, dualsense-ts) | dualsensectl rejects 0 as doing nothing; DSX UI text 0 to 2 decimals; DSX mod doc 0 to 255 | Probably one byte, different UI limits |
| Vibration frequency 0 | Off (gist, Sony) | DSX multi-vibration frequency 0 means 10 Hz | Do not send 0 |
| Vibration gating | Starts at "position and beyond" (Sony, Apple) | Runs at rest from zone 0 [HW22]; zone bytes do not restrict where it buzzes [HW8] | Treat the mask as unreliable; gate in software |
| Power reduction nibble | 0 to 7 (dualsensectl; one note, affects vibration-type effects only) | 0 to 0xA, trigger nibble "confirmed on hardware" by a tester (DS5 Dongle Studio) | Unresolved; relation to the system intensity menu unverified |
| Power reduction offset | byte 36 without the report ID [HW8] | "37" in the checkpoint counted the report ID | Same byte; resolved by counting |
| Bow bit order | Strength low 3 bits, snap next 3 in all five implementations read now | Checkpoint recorded a conflict [V1, V22] | Not reproduced; downgrade the old claim |
| DualSense-Windows legacy 0x26 layout | start inverted, frequency halved | Nielk1's mask layout | Unreconciled (legacy firmware path) |
| Multi-position vibration frequency order | frequency first (Sony, DualSenseY) | frequency last (DSX kit README) | Test before use |
| Trigger spring change | Sony changed 0.25 to 0.3 mm in 2022 (trade report, single) [H17] | Mechanism never changed (repair shop) [H18] | Unresolved, both single-source |
| Tango Works haptics | Mikami found the prototype too weak [CR4] | A search snippet said "too much" (unread) | Prefer the page read |
| Gran Turismo ABS | "Most effective use" of the trigger (2020) [CR18] | Later described as downplayed (search summary only) (search summary only) | Unresolved |
| Wired versus wireless strength | Opposite user reports [H33] | Sony product page says triggers may need USB [M17] | Tune over USB |
| Battery or latency Bluetooth vs USB | Nerd Stash: BT 0.98 ms beats USB 3.74 ms | Existing notes and Sony: USB preferred | Nerd Stash unreliable (no samples) [CR39] |
| Empty weapon | Native captures: late light wall (zones 6 to 7, strength 1) [CS26] | Mods: strong early wall (corpus median start 5 end 8 strength 6) | Native for design, mods as evidence of community taste |
| Destiny 2 triggers | Sony page carries the "Playable without Adaptive Trigger Effect" tag [GP25] | No feature line; reviews say none used [FP] | Unresolved |
| Altinsoy windows versus Sharma detection means | about minus 26 to plus 51 ms synchronous | 88 to 123 ms detection means | Different tasks; do not mix [CR7, CR8] |

### 8.2 Unverified or single-source

- Zone-to-raw line from two points on one pad (all zone boundaries other than 4 and 7 are my extrapolation); the claim that the snap occurs on entering the end zone is my reading of one measurement.
- Status and zone nibble layout and behaviour (byte 41 and 42 nibbles): measured by one fork's author; copies in three tools [HW6, HW7, HW8].
- Vibration frequency quantisation (1 kHz divisor, 251 gives 333 Hz): not re-verified; the source gist was not found again [V24].
- Weapon re-arm needing an Off cycle: one tool's observation [HW8].
- Arm release speed about one zone per 10 ms: one source [HW6].
- Per-shot kick distribution: n = 2 to 3 per gun archetype in the corpus; the checkpoint's earlier medians are not reproducible.
- All corpus values are community choices, not developer-tuned (except CS26, community-captured native packets); the corpus agent did not verify the DSX-scale-equals-Sony-scale assumption against DSX itself; several mods are AI-assisted or built from videos.
- DSX presets as DualSenseY reproduces them (section 2.1): untested.
- Outer Worlds 2: whether the PS5 build drives the triggers, and whether the toggle is off by default (one community guide); nothing on per-weapon feel.
- No measured force for any strength, no travel in millimetres or degrees, no noise or heat data, no failure rate, no latency with effects on or off.

### 8.3 Could not retrieve

- Astro Bot GDC 2025 talk content (members only; yt-dlp not installed).
- PlayStation Partners documentation and any Sony design guidelines (developer login).
- Reddit (HTTP 403 network-policy block; not circumvented), EA forum threads (bot wall, also via archive), Gaming Nexus, Tom's Guide, Gamepadla, GTPlanet, PC Gamer Cold War article body, Can I Play That and AbleGamers pages for Outer Worlds 2, Springer and PubMed pages for force perception (login or cookie walls), eLife Pacinian paper (load error).
- controllers.fandom.com wiki (Cloudflare challenge, HTTP 402 through the fetch tool; I did not try to bypass), Google Patents direct requests (bot check; text via the fetch tool, last part of US 12,109,487 unread).
- Nexus Mods (no public source): Cyberpunk 2077, Control (Nexus version), RDR2 2.0, Skyrim SE, Fallout 4, Tomb Raider. RE4 Remake enhanced mod: README only.
- Not re-read in this finish: Apple GameController docs, Valve's copy of Sony's header, Unreal Engine pages, Steam Input behaviour, the Game-Controller-Collective wiki, Microsoft GameInput.

### 8.4 Method limits
- Web pages were read through fetch tools that return an extraction answered against the agent's question, not raw HTML; some PDFs were decoded from raw bytes (Altinsoy abstract; Weddle sentences containing "ms"). Search summaries are marked as not read. GitHub sources were read from clones or raw files and are exact for parameter values.
- Four research agents wrote the notes I synthesised; I read their notes completely and checked the arithmetic of the summary medians only through the corpus agent's second script, not by recomputing myself. The source count is therefore as reported by the agents. The four agents' full notes (including all 438 corpus rows with provenance, the per-source claims and the lists of what could not be retrieved) are saved outside the repo at `/Users/jschnur/Library/Application Support/Claude/side-session-notes/local_33ab9263-ee3e-4cdc-8177-8534ddfc43cc/T22-notes/` (corpus.md, hardware.md, craft.md, gaps.md).

## 9. Sources

Numbering note: IDs are grouped by family. **FP:Sn** = the first pass; its 92 pages with URL, type, date and one line are in `docs/research/triggers.md` section 7 and are not repeated here. **H, V, G, R, K, M** (with a number or a letter code) = the checkpoint's six agents; the checkpoint carries their family names but not per-source URLs (their notes were lost), so they are listed by family below with that limitation stated. **CR, HW, GP, CS** = sources read in this finish, listed in full: CR = design craft and measurement (40), HW = hardware and vocabulary (25), GP = gap retry (54 entries, about 60 pages), CS = corpus repositories (35). Types: P primary (Sony, a developer, a paper, a patent, source code of the thing itself), S secondary (press), C community. "Thin" = little usable content. Counts are as reported by the agents.

### 9.1 Checkpoint families (URLs not preserved)

- H (hardware): teardowns and patents (Hackaday, The Loadout, Beebom, SlashGear, iFixit guides, news and answers, Sony patents US 11,524,224 and US 12,109,487, ResetEra, BGR, Notebookcheck, Push Square forum, Press Start, TechEnclave, PlayStation support, Wikipedia).
- V (vocabulary and code): Nielk1 gist and comments, selim gist, Linux hid-playstation, dualsensectl, SDL, Game Controller Collective wiki, Microsoft GameInput, Apple, Valve mirror of Sony's header, DualSense-Windows, Paliverse DSX and DSX-Mods, DualSenseY-v2, antimicrox, pydualsense, JoyShockMapper, Controlify, dualsense-ts, Altercode docs.
- G (game mods, 28 repositories): Cyberpunk, Fallout 4, Skyrim, Elden Ring, Starfield, Dead Space, DOOM 2016, Control, Tarkov, Monster Hunter Rise, DMC5, The Long Dark, Onimusha, Sekiro, Minecraft, Fallout and Skyrim adapters, RE4 (Mac and Windows), Tears of the Kingdom, Watch Dogs, Dying Light, RDR2, GTA V, Subnautica 2, Abiotic Factor.
- R (racing, presets, emulators): HorizonHaptics, RacingDSX, ForzaDSX, Forza-Dualsense, Forza-Horizon-DualSense-Python, beam_dsx and BeamNG pages, a7-impulse, ETS2, DSZ, OpenDS5 and its profile library, MissionControl PR 757, padctl.
- K and M (craft and measurement): multisensory timing papers, force perception papers, XInput, Unity, Steam Input, DS5 Dongle Studio captured effects, OpenChaos devlog, accessibility guidelines, sim-racing pedal vendors, finger fatigue papers, Returnal, Dead Space, Deathloop and Astro Bot developer pages, review sites for Outer Worlds 2 and Avowed.

### 9.2 Design craft and measurement (CR)

- CR1. https://blog.playstation.com/2021/05/13/how-housemarque-created-returnals-immersive-dualsense-controller-effects/ | Primary developer (Housemarque creative director), 2021-05-13 | Half pull then click then full pull alt-fire; implemented under a week after dev kit; first attempt "didn't click"; alt-fire ready pulse plus audio and visual aims for conditioned response; heaviest haptics reserved for
- CR2. https://videogameschronicle.com/news/astros-playroom-designer-says-bundled-ps5-game-helped-iterate-dualsense-for-nearly-two-years | Secondary of Famitsu interview with Doucet, 2020-10-06 | Weekly meetings with hardware team for about 2 years; internal tester comment "too strong of a recoil" passed to hardware
- CR3. https://gamedeveloper.com/game-platforms/-i-astro-s-playroom-i-devs-played-a-key-part-in-the-creation-of-the-ps5-s-dualsense | Secondary, 2020-10-06 | Same interview: hardware considered mechanics, game team gameplay
- CR4. https://techradar.com/news/ghostwire-tokyo-devs-made-sony-improve-the-ps5-dualsense-controller | Secondary, 2022-03-14 | Mikami felt prototype haptics and triggers were too weak; Sony improved after feedback. Note a ForTheWin search snippet reportedly said Tango felt them "too much"; unverified, conflict
- CR5. https://www.kitguru.net/gaming/mustafa-mahmoud/the-ps5-triggers-will-get-harder-to-press-as-players-tire-in-nba-2k21/ | Secondary of PS Blog dev statement, 2020-10-15 | Sprint trigger resistance grows as player energy drains
- CR6. https://www.electronicdesign.com/technologies/industrial/article/55396337/swiclick-defining-the-feel-of-tactile-switches | Vendor article, undated | Snap ratio definition and example numbers (67 percent, 70 to 85, 20 gf return, 0.25 mm travel)
- CR7. https://arxiv.org/html/2307.05451v1 | Paper (preprint), 2023 | Audio-haptic asynchrony thresholds, 15 participants, staircase; numbers in finding 9
- CR8. https://tu-dresden.de/ing/elektrotechnik/ias/aha/ressourcen/dateien/professur/publikationen/Altinsoy2003_-_Perceptual_aspects_of_auditory-tactile_asynchrony.pdf | Paper, 2003 (abstract decoded from raw PDF) | Windows of -26 to 51, -24 to 50, -13 to 28 ms
- CR9. https://pmc.ncbi.nlm.nih.gov/articles/PMC12251626/ | Paper (Sensors), 2025 | Load cell vs Hall pedal, n=19, no significant lap-time or feel difference
- CR10. https://simucube.com/news/load-cell-technology-for-sim-racing-pedals | Vendor, undated | Force-based braking builds muscle memory; 2000 N load cells; no ABS frequency
- CR11. https://www.slideshare.net/CSCJournals/quantifying-finger-strain-in-video-gaming | Paper (Proma, Imrhan, Ricard), 2018; first 100000 of 130144 characters read | Finger strain study, n=10, buttons not triggers
- CR12. https://pmc.ncbi.nlm.nih.gov/articles/PMC11814341 | Paper, 2025 | About 30 ms to perceive vibration over pulse
- CR13. https://learn.microsoft.com/en-us/gaming/accessibility/guidelines | Primary, v3.2 2023-06-08 | XAG 107 input, XAG 110 haptics; detail pages not read
- CR14. https://www.playstation.com/en-us/accessories/dualsense-wireless-controller/ | Primary Sony | Adaptive triggers described qualitatively; effects only in supporting games; PC may need USB
- CR15. https://knowledge.edge-online.com/p/how-did-team-asobi-make-the-best-game-of-2024 | Secondary, 2025-03-28 | Reports Doucet's GDC 2025 talk; no trigger content
- CR16. https://joltfly.com/disable-dualsense-adaptive-triggers-pc-crush-input-lag | Community blog | Unsourced latency and K/D claims
- CR17. https://kotaku.com/resident-evil-4-remake-adaptive-triggers-ps5-dualsense-1850281414 | Press | RE4: handgun light, shotgun heavier through triggers
- CR18. https://videogameschronicle.com/news/ps5-developers-reveal-how-their-games-use-dualsenses-adaptive-triggers-and-haptic-feedback | Press of dev statements, 2020-08-20 | Yamauchi: ABS the most effective use; Arkane: jam blocks trigger before animation
- CR19. https://www.pushsquare.com/news/2020/11/hands_on_best_uses_of_ps5_dualsense_controller_so_far | Press plus reader comments, 2020-11 | Cold War per-weapon kick and L2 weight by weapon; reader complaints on tap-fire and a tendonitis anecdote
- CR20. https://www.digitaltrends.com/gaming/resident-evil-4-dualsense-controller | Press | Heavier guns more left-trigger tension, "not overbearing"; R&C heavy repeated pulls painful
- CR21. https://blog.playstation.com/2026/04/28/marathon-bungie-shares-official-dualsense-edge-controller-setting-recommendations/ | Primary developer (Bungie via PS Blog), 2026-04-28 | R2 stop medium or short because most weapons fire before full travel; L2 input range 0 to 70 for quicker ADS
- CR22. https://www.playstation.com/en-gb/editorial/how-gran-turismo-7-harnesses-the-power-of-ps5/ | Primary Sony/Polyphony, undated | Rhythmic ABS catch-release; resistance cancelled at lock-up
- CR23. https://blog.playstation.com/?p=377367 | Primary developer (Capcom, Ampo), 2023-03-22 | RE4 trigger resistance varies with gun weight
- CR24. https://blog.playstation.com/?p=343900 | Primary (Bethesda content lead), 2020-11-23 | Deathloop jam lock; weapon-specific; promotional
- CR25. https://www.playstation.com/en-au/editorial/how-ps5-helped-make-ratchet-and-clank-rift-apart-possible/ | Primary (Insomniac, Daly), 2021 | Half-click single barrel, full both; triggers "behave differently"
- CR26. https://kotaku.com/my-hands-don-t-like-ps5-call-of-duty-s-adaptive-trigger-1845670412 | Press opinion, 2020-11 | Fatigue after about 1 hour; tension slows shots; keep on for campaign
- CR27. https://www.engadget.com/astros-playroom-nicolas-doucet-team-asobi-interview-143025371.html | Secondary interview, 2020-11-23 | About 80 tech demos; shooting range test
- CR28. https://www.hardwarezone.com.sg/entertainment/gaming/feature-interview-designer-astros-playroom-talks-about-playstation-5s-dualsense | Secondary interview, 2020-11-05 | Built situations around hardware; avoid "tech demo gimmicks"
- CR29. https://blog.playstation.com/2020/11/11/unleash-the-power-of-the-dualsense-wireless-controller-with-astros-playroom/ | Primary Sony, 2020-11-11 | Weaker handholds need lighter pull; thruster force scales with pressure
- CR30. https://www.immersion.com/wp-content/uploads/2021/03/UX-Impacts-of-Haptic-Latency-in-Automotive_Weddle_2013.pdf | Vendor review plus study, 2013 (rev. 2021), decoded from raw PDF | Under 30 to 50 ms feels instantaneous; over 100 ms hurts performance
- CR31. https://techradar.com/news/call-of-duty-vanguard-ps5-dualsense-support-is-coming-but-we-have-concerns | Press, 2021-10-26 | Sidearm moderate tension, heavy guns firmer, attachments add weight; SMG rattle concern
- CR32. https://blog.playstation.com/?p=363810 | Primary (Ghost Ship), 2022-04-18 | Charge-up vibration builds, kick on release; body discusses haptics more than triggers
- CR33. https://caniplaythat.com/2023/02/14/dualsense-edge-review/ | Accessibility review, 2023-02-14 | Trigger depth sliders good for limited strength; no adaptive trigger discussion
- CR34. https://www.svg.com/270780/the-crucial-reason-you-can-turn-off-this-ps5-controller-feature | Press quoting AbleGamers, 2020-10-30 | Injury and fatigue risk; ask for off switch
- CR35. https://microsoft.design/articles/haptics-design-and-implementation/ | Primary Microsoft, 2026-06-15 | Under 50 ms; match timing and intensity with audio; user control
- CR36. https://www.fanatec.com/ww/en/explorer/games/gaming-tips/mastering-vibration-feedback-on-wheels-and-pedals/ | Vendor | ABS pulses best with load cells; avoid overlap with in-game vibration; no Hz
- CR37. https://developers.meta.com/vr/design/haptics-best-practices/ | Primary Meta | Intensity by event frequency, short pauses, avoid continuous
- CR38. https://www.playstation.com/en-sg/accessibility/ | Primary Sony | Adaptive trigger intensity setting; assist controller auto-off
- CR39. https://thenerdstash.com/which-controller-has-the-lowest-input-lag-in-call-of-duty-warzone-and-black-ops-6 | Community blog, 2025 | DualSense 0.98 ms BT, 3.74 ms USB, Polling app; no samples
- CR40. https://circumspector.github.io/DS4WDocs/troubleshooting/input-delay-bt | Tool docs | DualSense usual 3 ms, min 1 ms; over 10 ms is flagged

### 9.3 Hardware and vocabulary (HW)

- HW1. gist.github.com/Nielk1/6d54cc2c00d2201ccb8c2720ad7538db (code, revisions 1-6) | C | 2021-2022 | effect factories, parameter ranges, official versus leftover modes
- HW2. same gist, 21 comments | C | 2021-2025 | provenance, layering impossible, power reduction untested, DSX GameCube note
- HW3. patents.google.com US11524224B2 (via fetch tool) | P | patent | zones P0-P9, 30 versus 32 example, no units
- HW4. patents.google.com US12109487B2 (first 100k chars) | P | patent | arm angle control, no zones
- HW5. LordVicky/OpenDS5 wiki Trigger Lab (via fetch tool) | C | 2026 | 5 percent steps, seven official effects, reactive modifiers
- HW6. ripps818/openpuck PR 19 and docs/DUALSENSE_HAPTICS.md | C | 2026-10-13 | measured status/zone nibble and 36z-25 fit
- HW7. awalol/DS5Dongle src/utils.h | C | 2026 | input/output struct with nibble names, comments
- HW8. artzox/DS5Dongle-Studio README, src/main.cpp, config.h, state_mgr.cpp, utils.h | C | 2026 | linear zone convention, re-arm, vibration at rest, power reduction
- HW9. ReynArts/ApexSenseBridge viiper patch, CHANGELOG, AdaptiveTriggerTranslation.cpp, issues 35/40/51/58 | C | 2026-10 | emulated status byte, real game packets
- HW10. Alia5/VIIPER docs/devices/dualsense.md, device/dualsense state/device/trigger_effect.go | C | 2026 | emulated status, zone = pos*10/256
- HW11. boykopovar/AnyPS5 PR 10112 | C | 2026-10-23 | PS API state names, weapon status read on hardware, strength units unknown
- HW12. UsersFirst/tandemonium-controller-lab issue 164 | C | 2026-12-01 | wire layout "to confirm on hardware"
- HW13. nowrep/dualsensectl main.c | C | current | CLI ranges and validators, attenuation
- HW14. Ohjurot/DualSense-Windows DS5State.h, DS5_Input.cpp, DS5_Output.cpp | C | current | legacy EffectEx layout, trigger feedback byte
- HW15. flok/pydualsense enums and output writer | C | current | Rigid/Pulse flag names
- HW16. Paliverse/DSX-Mods kit/README.md and examples | P (DSX) | 2026 | mod protocol v1 modes and ranges
- HW17. Paliverse/DualSenseX README (1.4.9 trigger interface) | P (DSX) | current | text/UDP trigger states and ranges
- HW18. WujekFoliarz/DualSenseY-v2 scePadCustomTriggers.cpp/hpp, udp.hpp | C | 2026-12 | DSX presets and mode names as bytes
- HW19. nsfm/dualsense-ts src/elements/trigger_feedback.ts | C | current | float-to-zone mapping, block builders
- HW20. libsdl-org/SDL SDL_hidapi_ps5.c (main) | P | current | no trigger effect or zone parsing
- HW21. torvalds/linux hid-playstation.c (master) | P | current | no trigger effect or zone parsing
- HW22. MaximumFreak/dsz README | C | 2026 | vibration at zone 0 runs at rest; power reduction unused
- HW23. Micah-Zheng/RacingSense DirectDualSenseOutput.cs (one line via grep) | C | current | zone = floor(pos/25.6)
- HW24. PlayStation support Edge page (search snippet only) | P | current | stops disable effects
- HW25. reWASD forum thread | C | undated | no numeric values posted (search snippet only).
- HW24 (PlayStation support, Edge stops) and HW25 are search snippets only.

### 9.4 Gap retry (GP)

- GP1. https://store.playstation.com/en-us/concept/10011796 and https://www.playstation.com/en-us/games/the-outer-worlds-2/ | primary (Sony store listing) | read 2026-12 | The feature line says only "Vibration function supported" (DualSense). It does NOT say "trigger effect supported", unlike Avowed (G12), Battlefield 6, Black Ops 6/7, Modern Warfare II/III and Warzone (G30-G33). The accessibility block does list "Playable
- GP2. https://www.gameshedge.com/the-outer-worlds-2-beginners-guide/ | community guide | 2025-10-29 | Says that if the triggers feel normal, the Adaptive Trigger feature is "off by default" on PS5 and gives a menu path (Settings, Controls, toggle). Rating C, 1 src. This is the only source for a game-side OW2 trigger toggle and for the off-by-default state. Re-read this
- GP3. https://sirusgaming.com/the-outer-worlds-2-ps5-review/ | secondary (small outlet) | 2025-11-18 | PS5 and PS5 Pro review; lists "DualSense feedback" as a positive: adds tension in firefights and subtle vibration when sprinting or taking hits. No per-weapon or per-trigger detail. Rating C-B, 1 src. It supports "some DualSense feedback exists" but does not n
- GP4. https://www.cgmagonline.com/review/game/the-outer-worlds-2-ps5/ (2025-10-23), https://psxextreme.com/reviews/ps5/the-outer-worlds-2/ (2025-11-17), https://currently.att.yahoo.com/att/outer-worlds-2-ps5-review-130000932.html (2025-10-23), https://spawningpoint.com/article/the-outer-worlds-2-ps5-review-sharper-satire-bigger-space-opera (2026-05-14), https://ani-game.com/review/the-outer-worlds-2-review/ | secondary | Five more PS5 reviews read in full-text search for dualsense, adaptive, haptic, trigger, rumble: none mentions the DualSense or triggers. Negative finding, rating B: press did not cover OW2 trigger behaviour.
- GP5. https://www.rpgsite.net/news/19799-the-outer-worlds-2-patch-1100-adds-time-of-day-advancement-console-gamepad-rebinding-and-more (2026-03-08, patch 1.1.0.0), https://playday.one/2025/12/10/the-outer-worlds-2-patch-1-0-6-0-now-vailable-full-notes/ (2025-12-10, 1.0.6.0), https://theouterworlds2.wiki.fextralife.com/Patch+Notes (full list, updated 2026-09), https://xboxera.com/2025/10/28/the-outer-worlds-2-patch-notes-detailed (day-one), https://www.pushsquare.com/news/2025/10/be-sure-to-download-the-outer-worlds-2s-day-one-patch-before-playing-on-ps5 | primary-derived patch notes | Searched for dualsense, adaptive, haptic, vibrat, trigger. No patch note mentions adaptive triggers, haptics or a trigger setting. Useful fact in 1.1.0.0: gamepad rebinding added on console and PC, but "L2 R2 triggers (PS5 only) are not currently able to be rebound due 
- GP6. Steam store API, https://store.steampowered.com/api/appdetails?appids=1449110 | primary | 2026-12 | Steam lists "Full controller support" and no DualSense-specific category. Rating A (absence only).
- GP7. https://pcgamingwiki.com/wiki/The_Outer_Worlds_2 | secondary | fetch returned a stub (799 bytes), no DualSense data. Not usable.
- GP8. https://blog.playstation.com/2023/02/27/how-obsidian-is-enhancing-the-outer-worlds-spacers-choice-edition-for-ps5-out-march-7/ | primary (Obsidian on PlayStation Blog) | 2023-02-27 | Re-read. Obsidian's own taxonomy: flamethrower gives "linear pressure"; automatic weapons give a pulse-like kickback per round; single-shot weapons (sniper, shotgun) mimic squeezing until the pin fires and the resistance lessens (a break-wall). R
- GP9. https://digitalchumps.com/the-outer-worlds-spacers-choice-edition-ps5/ | secondary | 2023 | Reviewer says the triggers were "utilized well" for shock cannons, plasma rifles and machine guns; wished for more rumble in cutscenes. Rating B-C, 1 src. Confirms the shipped game roughly matched G8.
- GP10. https://www.techradar.com/gaming/avowed-ps5-review | secondary | 2026-03-06 (read via web.archive.org direct) | Calls the port better than the original "largely due to" adaptive trigger and haptic integration; says Obsidian "fully" used both for melee strikes and spells; Quarterstaff added in the anniversary update. No per-weapon resistance numbers. R
- GP11. https://playfront.de/en/test-avowed-auf-ps5-ein-erbe-unter-druck/ | secondary | 2026-02-17 | Says fire spells and bow shots "feel physically distinct" through the triggers. Rating B-C, 1 src.
- GP12. https://store.playstation.com/en-us/concept/10012632 | primary | undated | Avowed lists "Vibration function and trigger effect supported" and "Playable without Adaptive Trigger Effect". Contrast with G1 (OW2 lacks the "trigger effect supported" line). Rating A.
- GP13. https://spawningpoint.com/article/avowed-ps5-review-obsidians-rpg-polished-at-last | secondary | 2026-04-09 | Calls DualSense integration "functional but unremarkable": basic combat haptics and trigger resistance on bows. Rating C, 1 src. Conflicts mildly with G10.
- GP14. https://www.rpgsite.net/feature/19647-avowed-ps5-full-game-impressions-anniversary-update-dualsense-graphics | secondary | read via web.archive.org | Impressions from the pre-anniversary 2.00 PS5 build: no haptics beyond default rumble and no motion controls. Superseded by the shipped version (G10-G13). Rating C; only useful as a record that the first PS5 build lacked support.
- GP15. https://eternity.obsidian.net/news/avowed-anniversary-update-and-playstation-5-version-both-available-now | primary | 2026 | Obsidian's release post: no DualSense or trigger detail found in the text (searched). Negative finding, rating B.
- GP16. https://gdcvault.com/play/1035347/Feel-the-World-The-DualSense | primary (GDC Vault page) | GDC 2025 | Speaker Masayuki Yamada (Sony Interactive Entertainment, Team Asobi lead gameplay programmer), "Presented by Sony", audio-track format. Description: haptics and adaptive triggers for ground textures, power-up abilities and physical-object interactions; covers ho
- GP17. https://www.cheatcc.com/articles/why-astro-bot-is-the-best-demo-the-dualsense-could-ask/ | secondary | 2026-10-02 | Gives talk length (about 28 min, captions in four languages) and repeats the abstract. Its trigger content is generic: spring suit charge, Monkey Suit (weaker handholds need a lighter pull), SSD Speedways thrusters whose force rises with pressure, all from Sony's 2020 blog. 
- GP18. https://blog.playstation.com/?p=343436 | primary | 2020-11-11 | Astro's Playroom: Monkey Suit tension, SSD Speedways thrusters ("feel the force of each jet increase the more pressure you apply"), Spring suit trigger loosens/tightens the spring. Rating A. Design pattern: trigger pressure as an analogue input with a physical-object metaphor,
- GP19. https://www.pushsquare.com/features/interview-the-making-of-astro-bot-the-ps5s-next-great-exclusive (2024-06-17) and https://www.gamedeveloper.com/design/astro-bot-s-next-solo-title-takes-him-from-tech-demo-mascot-to-lead-material (2024-06-12) | secondary (interviews) | Doucet on the sponge power-up: began as an isolated adaptive-trigger demo to capture "full of water, squeeze, then lighter" (resistance that decays as you press); then became a power-up. Rating B (two outlets, same underlying interview). Design pattern: resistance that decay
- GP20. https://www.gfinityesports.com/article/astro-bot-developer-created-a-team-just-for-dualsense-features | secondary | 2024-07-16 | Team Asobi made a 3-4 person "DualSense 2.0" team dedicated to the controller. Rating C-B, 1 src (Doucet to a YouTuber).
- GP21. https://www.videogameschronicle.com/features/astro-bot-how-team-asobi-has-turned-playroom-into-a-galaxy-sized-sequel | secondary | 2024-06-12 | Same DualSense 2.0 detail; trigger-pushed boxing-glove arms (each trigger throws a punch). Rating B.
- GP22. https://en.wikipedia.org/wiki/Astro_Bot | tertiary | 2024+ | Accessibility settings include disabling gyro, haptics and adaptive triggers. Rating B (cites outlets).
- GP23. https://blog.playstation.com/2024/09/09/astro-bot-how-team-asobi-created-a-unified-vision-for-fun/ | primary | 2024-09-09 | Q&A with Team Asobi; no trigger-tuning detail. Negative finding.
- GP24. https://www.playstation.com/en-sg/accessibility/ | primary | undated | Sony frames Trigger Effect Intensity (Off, Weak, Medium, Strong (standard)) as an accessibility setting alongside vibration intensity; describes "Accessibility Tags" by which developers declare features, which players see in the PlayStation Store. Rating A. The searches also retu
- GP25. https://www.playstation.com/en-us/games/destiny-2/ (and the Outer Worlds 2, Avowed, Far Cry 6 pages above) | primary | Sony's tag definition, read on the pages: "Playable without Adaptive Trigger Effect" = you can play without the adaptive resistance in the triggers turned on. Rating A. Pattern: Sony's own accessibility vocabulary treats resistance as something every game should be playable without. The ta
- GP26. https://www.gamedeveloper.com/game-platforms/the-ps5-dualsense-gamepad-doubles-down-on-dream-of-next-gen-immersion (2020-04-07) and https://gamedeveloper.com/game-platforms/-i-astro-s-playroom-i-devs-played-a-key-part-in-the-creation-of-the-ps5-s-dualsense (2020-10-06) | secondary | Sony says the controller design followed talks with developers about touch; Astro team and hardware team iterated the features for "nearly two years". Rating B. No guideline text.
- GP27. https://www.gamesradar.com/ps5-developers-make-the-dualsense-controller-sound-like-magic-in-new-breakdown (read via web.archive.org) | secondary | 2021 | First-party and partner developers on triggers: Deathloop (jammed gun blocks the trigger), Rift Apart Enforcer (resistance around half pull, pull through for the second barrel), GT7 (ABS-like pulse), Horizon FW (weapons "feel more unique"), Godfall (feel which weapon you hold with
- GP28. Patents: https://hothardware.com/news/sony-ps5-dualshock-5-adaptive-triggers-patent-filing (2020-01-17) | secondary | Sony filing describes a climbing mechanic in which each trigger is a hand and too light a pull drops you, too hard damages; Jim Ryan quoted on bow-draw feel. https://www.notebookcheck.net/Sony-patent-shows-how-DualSense-PS5-haptic-feedback-could-become-more-immersive-in-new-controllers.1
- GP29. https://www.playstation.com/en-id/support/hardware/personalize-edge-controller/ (first-pass S61, re-confirmed through a search summary and https://reviewed.com/gaming/content/sony-dualsense-edge-comfort-and-customizability, 2023-04-04) | Sony: trigger effects do not work when the stop sliders are on medium or shallow; Reviewed.com says adaptive effects still apply at the default stroke. Rating A (Sony) plus B (Reviewed).
- GP30. https://www.resetera.com/threads/dualsense-triggers-failing-for-some-users.349477/ | community | Dec 2020 (the page's published stamp is unreliable) | 11-page thread; first post: R2 "snap" and loosen during Miles Morales; the replies report R2 over-sensitivity, a loud but still working trigger at 100+ hours, and heavy-trigger-use games (FIFA, Demon's Souls, Man Eater named). Supplie
- GP31. https://hothardware.com/news/playstation-5-users-complain-of-broken-dualsense-adaptive-triggers | secondary | 2020-12-24 | Blames the "puny spring" (dislodged or failing); says it is "hard to tell how widespread" the issue is; recommends warranty replacement. Rating B. Explicit non-quantified.
- GP32. https://bgr.com/tech/ps5-dualsense-adaptive-trigger-breaking-loose-fix/ | secondary | 2020-12-25 | Not necessarily widespread; Sony reportedly aware and replaces. Rating B-C.
- GP33. https://playfront.de/en/?p=1023145 | secondary | 2020-12-25 | States (as opinion) that the mechanism of plastic gears and springs wears with push against resistance; cites a Reddit report of a snap; recommends direct exchange. Rating C: the wear statement is the outlet's inference, not measured.
- GP34. https://www.ifixit.com/Teardown/PlayStation+5+Teardown/138280 | primary (teardown) | 2020-11 | Half the controller's internal volume is triggers and haptics; the trigger works as a normal trigger with a plastic frame, metal pin and spring "without the rest of the fancy parts"; the adaptive part is a worm gear driving a gear and arm that rises to resist R2, with 
- GP35. https://hackaday.com/2021/09/13/how-the-ps5s-genuinely-clever-adaptive-triggers-work/ | secondary | 2021-09-13 | Worm gear plus motor can move the lever in or out of position; permits sharp breakpoints and active push-back. Commenters debate back-driving a worm gear. Rating B for the mechanism, no wear data.
- GP36. https://www.ifixit.com/Guide/DualSense+Controller+v2+Adaptive+Trigger+Replacement/156129 and https://www.ifixit.com/Device/DualSense_Controller_v2 | primary | undated | iFixit sells and documents an adaptive trigger replacement for current DualSense units; a trigger-button cover set is also sold; Answers threads: squeaking right trigger (772766) and trigger auto-activating after a Hall-effect mod on a V3 board (935771). Rating A for existence of
- GP37. https://www.resetera.com/threads/ps5-owners-how-many-of-you-have-turned-off-the-trigger-effect-on-the-dualsense.553804/ (pages 1 and 4) | community | after 2022 | Poll-style thread. Several players keep the effect on Weak or Off because of distrust of spring durability, battery use and hand strain (one user says Strong or Medium preceded an RSI that took months to recover, one works with their hands and avoids repetitive strain). A se
- GP38. https://www.cheatcc.com/articles/how-the-dualsense-s-haptic-motors-actually-work/ | low-reliability secondary | 2026-09-29 | States "no evidence the resistance itself causes wear beyond normal use" and describes the worm gear lever; cites unnamed iFixit forum reports of uneven rumble motors. Rating D (same site as G17, unsourced claims).
- GP39. Sony's setting lists (Strong (standard), Medium, Weak, Off): https://www.reviews.org/au/games/how-to-disable-dualsense-haptic-feedback-and-adaptive-triggers/ (2020-11-11) and https://www.powerpyx.com/ps5-how-to-turn-off-r2l2-trigger-intensity/ (2020-11-07), plus Sony's accessibility page (G24). Rating B-A. reviews.org adds that when the DualSense microphone is in use, vibration intensity and trigger effect intensity default to Weak, a platform behaviour; that is a 2020 single secondary claim (rating C). Implication: players on voice chat may be running weaker effects than testers. | 
- GP40. https://gist.github.com/selimrecep/21be9aec0751219ebe4c12d8d81c9ed3 (output report notes) | community, reverse-engineered | undated | Output report byte 37: lower nibble reduces main rumble motors, upper nibble reduces trigger "effects" by 0 to 7 steps of 12.5 percent each; the note says this does not affect the regular trigger motor settings, only repeating effects. Rating C. This is plau
- GP41. https://raw.githubusercontent.com/microsoftconnect/GameInput/main/companion/DualSense/README.md | primary-ish (Microsoft sample) | undated | Ranges: Feedback position 0-9, strength 0-8; Weapon start 2-7, end up to 8, strength 0-8; Vibration position 0-9, amplitude 0-8, frequency 0-255. States positions and strengths are protocol indices, "not calibrated force", and that physical-force equivalenc
- GP42. https://www.digitaltoday.co.kr/en/view/75148/ps5-dualsense-edge-buttons-require-more-force-than-switch2-pro-controller-test (2026-06-26) and https://www.gigazine.net/gsc_news/en/20260625-game-controller-force | secondary | LTT Labs force gauge on face buttons only (DualSense Edge requires 30-40 gf more than the Switch 2 Pro; the Edge is about 117-136 gf by button; ordinary real presses exceeded 200 gf; boost-hold in Rocket League over 300 gf). Rating B. Not triggers and not intensity levels; useful only as
- GP43. https://www.resetera.com/threads/ps5-owners-how-many-of-you-have-turned-off-the-trigger-effect-on-the-dualsense.553804/ (G37) and https://theplayjournal.com/best-adaptive-trigger-settings-for-ps5-games/ (2026-09-07; says the system setting is a "cap", lists only Off/Weak/Strong, which contradicts Sony's four levels). Rating D for the playjournal claims (wrong level list, no measurement). The idea that system intensity caps game effects is plausible but unsourced. | 
- GP44. https://www.playstation.com/en-us/games/call-of-duty-modern-warfare-iii/ , .../call-of-duty-modern-warfare-ii/ , .../call-of-duty-warzone/ , .../call-of-duty-black-ops-6/ , .../call-of-duty-black-ops-7/ | primary | Each lists "Vibration function and trigger effect supported". Rating A. Confirms shipping trigger support through the 2025 title.
- GP45. https://www.callofduty.com/blackops6/ps5 (read via web.archive.org) | primary (Activision) | 2024 | "Adaptive triggers create the feeling of pressure on the trigger in varying degrees", for weapon handling. Rating A for the claim; no per-weapon detail. The MW3 official page returned only a stub.
- GP46. https://seekingtech.com/how-to-enable-or-disable-adaptive-triggers-in-call-of-duty-modern-warfare-3/ | secondary | 2023-10-09 | MW3 option is "Trigger Effect" in the Controller tab; the in-game description says it "provides feedback via deadzone, resistance and vibration" on L2 and R2. Rating B-C. Useful: the shipped setting is a single on/off, described as three ingredients (deadzone, resistance, vi
- GP47. https://gamespot.com/articles/best-settings-for-cod-modern-warfare-3-controller-layouts-sensitivity-and-more/1100-6518288/ (2023-10-10); https://www.gamepro.de/artikel/call-of-duty-black-ops-6-warzone-beste-controller-einstellungen-ps5-xbox-pc,3421784.html (2024-11-19); https://www.ppe.pl/poradniki/308916/... (2022-11-18, Warzone 2) | secondary | All three tell players to turn Trigger Effect off for multiplayer: GameSpot (MW3) says the effect reduces precise aiming; GamePro (BO6) says triggers give resistance and vibrations that "only disturb" multiplayer; PPE (Warzone 2) says the extra force needed adds delay. Rating B-C: opinio
- GP48. https://www.charlieintel.com/black-ops-cold-war/how-to-disable-adaptive-triggers-for-black-ops-cold-war-on-ps5-67023/ (2020-12-01) and https://www.kitguru.net/?p=493775 (2020-11-12; quotes Cold War lead designer: adaptive triggers and haptics "tuned" for each weapon) and https://wccftech.com/dualsense-haptics-is-tuned-individually-for-every-weapon-in-black-ops-cold-war/ (2020-11-10) | secondary | Cold War: per-weapon tuning claimed; guides advise off for MP. Rating B.
- GP49. https://www.playstation.com/en-us/games/battlefield-6/ | primary | 2026-06 | Sony page copy: triggers that "simulate shouldering weapons" and trigger feedback that varies by weapon. Rating A.
- GP50. https://dotesports.com/battlefield/news/how-to-turn-off-adaptive-triggers-battlefield-6 (2025-08-15) and https://allthings.how/battlefield-6-turn-off-dualsense-adaptive-triggers-on-ps5-and-pc (2025-10-11) | secondary | Beta-era: effects simulate recoil with resistance on L2/R2; no in-game switch; use system Trigger Effect Intensity or Steam Input. Rating B.
- GP51. https://blog.playstation.com/?p=408166 (2025-07-31) | primary | BF6 hands-on: Kinesthetic Combat system covers recoil telegraphing in visuals; no trigger details in the text I read. Negative finding.
- GP52. Destiny 2: https://www.playstation.com/en-us/games/destiny-2/ lists the accessibility tag "Playable without Adaptive Trigger Effect" but no "trigger effect supported" feature line. https://www.psu.com/news/destiny-2-update-2-27-adds-native-dualsense-pc-support-... (2021, first pass) and a search summary of an undated Looper article saying PS5 uses no DualSense features. Rating B for the page text; the actual trigger behaviour in 2025-2026 stays unverified. Conflict: tag present, feature line absent. | 
- GP53. Apex Legends: https://www.dexerto.com/apex-legends/is-apex-legends-coming-to-next-gen-consoles-ps5-xbox-series-x-1417342/ | secondary | 2024-02-06 | Says 120 Hz, adaptive triggers and haptics become functional with the Season 20 update on 2024-02-13. Rating B-C, 1 src for the date. EA's bug report that the trigger option greys out under a custom button layout (https://forums.ea.com/idea/apex-legends-bug-reports-en/adapti
- GP54. Far Cry 6: https://www.playstation.com/en-us/games/far-cry-6/ | primary | Page says "PS5 Version Vibration function and trigger effect required" (a platform-feature line) and carries the tag "Playable without Adaptive Trigger Effect". Rating A. The game's pre-launch quotes (director confirms triggers and haptics, Play magazine on weapons and vehicles) are from s

### 9.5 Corpus repositories (CS)

- CS01. https://github.com/tpetsas/control-dualsense-mod | primary (source code; last commit in clone 2026-03-01) | Control: Per-Service-Weapon-form L2/R2 via DualSensitive lib (DSX-scale params + raw bytes)
- CS02. https://github.com/tpetsas/dead-space-dualsense-mod | primary (source code; last commit in clone 2026-03-28) | Dead Space (2023): 8 weapons, L2/R2 table, GameCube-profile empty-clip click
- CS03. https://github.com/tpetsas/doom-2016-dualsense-mod | primary (source code; last commit in clone 2026-03-22) | DOOM (2016): ~15 weapons and their mods, L2/R2 table
- CS04. https://github.com/Killface1980/DualSense4Rockstar | primary (source code; last commit in clone 2024-11-15) | GTA V, Red Dead Redemption 2: Script-hook mods; effect params are game-state lerps (ranges recorded)
- CS05. https://github.com/dvize/DSXSkyrim-NG | primary (source code; last commit in clone 2026-04-08) | Skyrim SE/AE: Per-category defaults for melee, block, bow, magic
- CS06. https://github.com/dvize/DSXFallout4 | primary (source code; last commit in clone 2026-04-07) | Fallout 4: Per-category aim/fire/block/attack defaults
- CS07. https://github.com/Vladislav-Kirnats/RE2-Adaptive-Triggers-Mod | primary (source code; last commit in clone 2026-04-09) | Resident Evil 2 Remake: Per-weapon-type profile with kick vibration + frame duration
- CS08. https://github.com/KevinX8/dusklight-dualsense-mod | primary (source code; last commit in clone 2026-11-05) | Zelda Twilight Princess PC port: Sony-scale effects per action
- CS09. https://github.com/AInine9/Onimusha-DualSense | primary (source code; last commit in clone 2026-10-01) | Onimusha: Way of the Sword: Mostly relays game-native profiles; two hand constants
- CS10. https://github.com/WujekFoliarz/Dying-Light-1-DUALSENSE-MOD | primary (source code; last commit in clone 2026-03-29) | Dying Light 1: Sony SDK-style params per animation type
- CS11. https://github.com/Feche/beam_dsx | primary (source code; last commit in clone 2025-12-24) | BeamNG.drive: Vehicle effects with timeOn ms bursts
- CS12. https://github.com/faddix/BeamNG_DualSense | primary (source code; last commit in clone 2026-09-10) | BeamNG.drive: ABS/slip AutomaticGun, brake resistance
- CS13. https://github.com/SYSTEMATI0N/WF2_DSX | primary (source code; last commit in clone 2026-06-23) | Wreckfest 2: Telemetry mapper: ABS, lock-up, TCS, surface
- CS14. https://github.com/Theaninova/ArtOfRallyDSX | primary (source code; last commit in clone 2022-11-29) | Art of Rally: Machine throttle + resistance brake
- CS15. https://github.com/haritha99ch/HorizonHaptics | primary (source code; last commit in clone 2026-12-11) | Forza Horizon 6/5: Direct-HID; gear burst and collision burst durations
- CS16. https://github.com/HamzaYslmn/Forza-Horizon-DualSense-Python | primary (source code; last commit in clone 2026-12-02) | Forza Horizon: Has CLAUDE.md + AGENTS.md; ABS/rev/gear thump ms
- CS17. https://github.com/Micah-Zheng/RacingSense | primary (source code; last commit in clone 2026-05-18) | Forza / DiRT: Fork lineage of ForzaDSX/RacingDSX; default profiles
- CS18. https://github.com/cosmii02/RacingDSX | primary (source code; last commit in clone 2025-03-29) | Forza (ForzaDSX/RacingDSX): Original default profiles (brake differs from RacingSense)
- CS19. https://github.com/patmagauran/ForzaDualSense | primary (source code; last commit in clone 2023-11-23) | Forza Motorsport/Horizon: Documented ini defaults
- CS20. https://github.com/woodsi3/forza-dualsense-decky | primary (source code; last commit in clone 2026-07-15) | Forza Horizon (SteamOS): Legacy 0x06 vibration; gear kick ms
- CS21. https://github.com/niczapol/dmc5-dualsense-mod | primary (source code; last commit in clone 2026-09-02) | Devil May Cry 5: Per-character effects
- CS22. https://github.com/WujekFoliarz/tpp-mod | primary (source code; last commit in clone 2026-11-09) | MGSV: TPP / MGO: Per-weapon DSX presets (same table also seen in alicealys/tpp-mod via code search)
- CS23. https://github.com/dvize/TarkovDSX | primary (source code; last commit in clone 2024-04-02) | Escape from Tarkov (SPT): Per-weapon fire-mode config
- CS24. https://github.com/WujekFoliarz/MGSV-Ground-Zeros-DualSenseMOD | primary (source code; last commit in clone 2024-07-08) | MGSV Ground Zeroes: Raw-byte trigger modes
- CS25. https://github.com/WujekFoliarz/HLA-NoVR-DualSense | primary (source code; last commit in clone 2024-08-11) | Half-Life: Alyx NoVR: Raw-byte trigger modes per weapon
- CS26. https://github.com/artzox/DS5Dongle-Studio | primary (captured) (source code; last commit in clone 2026-11-16) | Doom TDA, R&C, Returnal, TLOU, Days Gone, Indiana Jones, Pragmata, Spider-Man, GoW, etc.: Effect bytes captured from native PS5-format games, decoded by my script
- CS27. https://github.com/artzox/DS5Dongle-Studio | community (source code; last commit in clone 2026-11-16) | Control, RE4, Dishonored 2, Oblivion, Tomb Raider, Callisto, Kena, Stray, Spyro, GoW, Burnout: Exported community game profiles; only states not already in S26 listed
- CS28. https://github.com/LordVicky/OpenDS5-Profiles | community (source code; last commit in clone 2026-07-19) | Clair Obscur, MOUSE: P.I., NieR Replicant, Stray: Percent-scale profiles converted with the app's own formulas
- CS29. https://github.com/marcoswferreira/dualsense-studio | community (source code; last commit in clone 2026-11-27) | (generic presets): 4 built-in presets
- CS30. https://github.com/AmethystSabre/Truck-Sim-AT | primary (source code; last commit in clone 2025-08-13) | Truck sim (ETS2/ATS telemetry): Speed-based throttle, brake Machine
- CS31. https://github.com/josealissonbr/RocketLeague-DualSenseAT-Mod | primary (source code; last commit in clone 2022-03-27) | Rocket League: One static packet
- CS32. https://github.com/patrickdeangelis/SongsForAHero-DualSense | primary (source code; last commit in clone 2026-11-29) | Songs for a Hero: Sony-scale, strength user-scaled (default 3)
- CS33. https://github.com/julher625/CrashSense | primary (source code; last commit in clone 2026-12-01) | Crash Bandicoot N.Sane Trilogy: Rest triggers + impact bursts
- CS34. https://github.com/tearncolour/CDL-BusDriver | primary (source code; last commit in clone 2026-11-13) | CDL-BusDriver (host game not verified): Vehicle effects with pulse durations
- CS35. https://github.com/hababa2/Nihility | primary (source code; last commit in clone 2026-10-16) | Nihility (engine): Normalized-float weapon effect only

Supporting corpus sources with no rows: tpetsas/dualsensitive (defines the DSX-scale profiles and masks amplitude), LordVicky/OpenDS5 (conversion formulas; Claude co-authored commits), Paliverse/DSX-Mods (mod catalog), MysteriousAeon/control-dualsense-linux, KieuTuanPhuong/adaptive-trigger-mod, LittleBitUA/DownpourRecomp (states Claude Code assistance), RomarioCyrus/RE4R-DualSense-Enhanced-Edition (README only), ReynArts/ApexSenseBridge.
