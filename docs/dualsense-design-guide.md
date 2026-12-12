# DualSense design guide

Read this before you design or tune anything the player feels. Its appendix is the three research files in `docs/research/`. Research date: 2026-12-11.

## 1. Purpose and how to use this guide

- Work in this order of priority: adaptive triggers, rumble and haptics, light bar, speaker.
- The speaker rule is fixed by the owner. The speaker plays only specific diegetic sounds from an allowlist (the owner's example is a game that plays only police radio). It never plays a copy of game audio.
- Every rule has a grade: strong (several independent sources, one primary), moderate, weak (one source or inference), or our judgement.
- "Ours to tune" means no source gives the value. Set it by playtest and record it here.
- Numbers from a community mod or tool preset are labelled. No shipped game publishes its trigger or haptic values.

## 2. Principles

Terms used below. The **break** is the point in a trigger pull where the shot fires. **Main fire** and **alternative fire** are the game's two trigger profiles per weapon. The **audio path** is haptics derived from the game's audio. The **rumble path** is our synthesised version of the game's two-motor rumble. The **haptic gate** decides when the audio path may reach the actuators.

1. **Carry information, not a constant effect.** Returnal kept output at a middle level and saved peaks for rare events (`research/haptics.md` section 1).
2. **Give every effect a job.** Praised effects carry a second stage or a signal, such as Returnal's aim then alt-fire (`research/triggers.md` section 2.1).
3. **Show state by absence.** A limp trigger means empty in Deathloop (`research/triggers.md` section 2.1).
4. **Do not mirror the game mix into the actuators.** Returnal's audio team tried and said it failed. In a CHI 2026 study, 14 of 15 raters disliked haptics from continuous loud sound (`research/haptics.md` sections 0 and 2.2).
5. **One stream owns the actuators.** SDL, a macOS tool and a hobby project report that legacy rumble locks out audio haptics (`research/haptics.md` section 0).
6. **Fatigue is the documented complaint.** Reports name heavy resistance on frequent pulls. Nobody measured it (`research/triggers.md` section 2.2).
7. **Keep a few legible families.** The first Outer Worlds on PS5 uses flame, automatic and single-shot (`research/triggers.md` section 2.1).
8. **Players need an off switch and a real strength scale.** Sony, Doom Eternal and Vanguard provide them (`research/lightbar-speaker-options.md` section 3).

## 3. Rules

### Adaptive triggers

Evidence pointers in this subsection are to `research/triggers.md` unless named.

- **T1.** Release both triggers while the game is initialising, loading a level, paused, in a menu or conversation, and while the player is dead. Why: resistance with no action behind it is noise. Evidence: strong, section 5 (R10).
- **T2.** Release the fire trigger when the magazine is empty. Why: absence is the clearest empty-gun cue. Evidence: strong, section 5 (R8).
- **T3.** Release the fire trigger during reload and while holstered, and restore it when the reload ends or is interrupted. Why: the game pauses triggers for both. Evidence: moderate, section 5 (R9).
- **T4.** Give SemiAutomatic weapons one break with a release, early in the pull. Why: single-shot weapons fire before full travel. Evidence: strong for break and release, weak for positions, section 5 (R1).
- **T5.** Give Automatic weapons light feedback at the break plus a per-round vibration, with no sustained heavy resistance. Why: fatigue complaints concentrate on sustained resistance. Evidence: strong, section 5 (R2).
- **T6.** Build a per-shot kick as a short vibration burst, then restore the base effect. Why: the hardware cannot layer two effects. Evidence: moderate, section 5 (R3). While the trigger is still held past the click, restore Off rather than the click, and the click only once the trigger is back before it: a Weapon re-arms only below its start, and whether re-sending it under a finger past its end brings the wall back is unmeasured (`research/triggers-craft.md` 0 item 5, 4.3, 4.7, section 5 test B). Make a kick at least 30 ms, the shortest burst a fingertip feels as a buzz rather than a tap (`research/triggers-craft.md` 4.3, [CR12], a different actuator).
- **T7.** Give Charge weapons a rising resistance ramp, a felt cue at full charge, and a release on fire. Why: Metro, Doom Eternal and Horizon show charge this way. Evidence: strong for ramp and cue, weak for slope numbers, section 5 (R4).
- **T8.** Give Burst weapons one break per burst, and BurstCharge a charge ramp then one break per burst. Why: no shipped game describes these modes, so this builds on T4 and T7. Evidence: weak, section 5 (R5, R6). A kick per round of the burst rides on the one break (`research/triggers-craft.md` 7.3, weak).
- **T9.** Give Melee a brief resistance or kick tied to the swing, and never hold resistance. Why: Avowed and Callisto use swing-length effects. Evidence: moderate, weak on values, section 5 (R7). The first version said Off, which the research does not support.
- **T10.** Keep the aim or alternative-fire trigger light or unmodified unless the weapon has a second stage. Why: no source says players like L2 resistance. Evidence: moderate, section 5 (R11).
- **T11.** Signal alternative-fire or recharge readiness with a brief trigger pulse where such a state exists. Why: Returnal and Rift Apart do. Evidence: moderate, section 5 (R17).
- **T12.** Cap resistance magnitude, not only scale it, on any effect active during a held or repeated pull. Why: a scale alone leaves the strongest profile strong. Evidence: moderate that capping matters, weak on where, section 5 (R13).
- **T13.** Do not rely on trigger positions 7 to 9 as the only cue. Why: Sony says effects stop at medium and shallow DualSense Edge stops. Evidence: moderate, section 5 (R14).
- **T14.** Keep the game's own fire threshold reachable, and make any locked or very heavy state rare, short and game-signalled. Why: players report resistance causing missed input. Evidence: weak, section 5 (R15).
- **T15.** Send an effect only on a state change, skip identical effects, re-send after a reconnect, and send Off for any state you cannot classify. Why: a stuck effect is worse than none. Evidence: weak to moderate for dedupe and reconnect (section 5, R16), our judgement for Off on unknown states.
- **T16.** The press the game sees must coincide with the effect's break: report the trigger as released until the effect lets go, then pressed, with hysteresis (`fire_at_break`, `[triggers]`). Find the break from the pad's own status bytes (zone and effect status in each input report), not from a guessed mapping of zones onto the 0-255 value. Why: on PC the game fires as soon as the analog value passes its own small threshold, so with a Weapon effect of start 4, end 6 the shot came before the click. The owner's first play test (2026-12-11) found "the points aren't correct for actually firing"; a second one, with the break placed from an even split of the zones over 0-255 (press at raw 153), found the gun still fired before the finger reached the resistance, so that mapping was wrong. The measured fit on a real pad is raw about 36 per zone less 25, so the click starts near raw 119 and snaps near 191 for start 4, end 6, and zones 8 and 9 lie past full travel. Evidence: the owner's two play tests; openpuck's measurement on one pad. Keep the raw mapping as a fallback only, and never let a status that is stuck keep the trigger from firing.
- **T15.** Send an effect only on a state change, skip identical effects, re-send after a reconnect, and send Off for any state you cannot classify. Why: a stuck effect is worse than none. Evidence: weak to moderate for dedupe and reconnect (section 5, R16), our judgement for Off on unknown states.
- **T16.** The press the game sees must coincide with the effect's break: report the trigger as released until the physical trigger passes the point where the effect lets go, then pressed, with hysteresis (`fire_at_break`, `[triggers]`). Why: on PC the game fires as soon as the analog value passes its own small threshold, so with a Weapon effect of start 4, end 6 the shot came well before the click, and the owner's first play test (2026-12-11) found "the points aren't correct for actually firing". DSX calls this a trigger threshold. Evidence: the owner's playtest; the zone-to-raw mapping is ours to calibrate (`ow2ds_tool trigger-cal`).

### Haptics and rumble

Evidence pointers in this subsection are to `research/haptics.md` section 6.1 unless named.

- **H1.** Band-limit the captured audio before any other processing, and never send the full mix. Why: Returnal's mirroring attempt failed and high frequencies make the controller audible. Evidence: strong as a principle, weak as a value (R1).
- **H2.** Drive the audio path from onsets and energy change, not level alone. Why: sustained content never crosses an onset test repeatedly. Evidence: moderate (R2).
- **H3.** Mute the audio path on pause, menu, loading and conversation from game state, and keep speech haptics opt-in. Why: state is the only reliable stop for dialogue. Evidence: moderate (R3).
- **H4.** Keep the audio path's baseline below full scale and below the rumble path, and reserve peaks for events. Why: a mid baseline makes peaks readable. Evidence: moderate (R4).
- **H5.** Duck the audio path while synthesised rumble plays. Why: Assassin's Creed Shadows ducks by priority. Evidence: moderate as a principle, weak on values (R5).
- **H6.** Synthesise game rumble into the haptic stream, and never send the legacy rumble report while the audio path is active. If legacy is the only option, send only the compatible-vibration flag and zero the motors afterwards. Why: three sources report a lockout. Evidence: strong (R6), moderate for the fallback (R7).
- **H7.** Shape synthesised rumble as low-frequency carriers with short ramps and decays, and lift weak values with a compressive curve. Why: flat blocks feel mushy and 8-bit output rounds faint effects away. Evidence: moderate for shaping (R8), weak for the curve (R9).
- **H8.** Open the haptic gate only when something needs the actuators, and hold it briefly after it closes. Why: back-to-back transients blur. Evidence: moderate for gating (R18), weak for the hold (R12).
- **H9.** Bound latency with a drop-oldest queue so delay never grows. Why: DSX users report delay growing over a session. Evidence: moderate (R10).
- **H10.** Lower gain after sustained high drive. Why: Saros limits fatiguing output. Evidence: weak (R13).
- **H11.** Treat Bluetooth as a degraded mode with its own gain and cutoff. Why: its haptic stream is 3 kHz and 8-bit. Evidence: moderate (R16).

### Light bar

Evidence pointers in this subsection are to `research/lightbar-speaker-options.md` section 5.2 unless named.

- **L1.** Answer player damage with a brief flash that returns to the previous state. Why: Hogwarts Legacy does, and Sony's DualShock 4 launch post names damage. Evidence: strong for the concept, timing is ours (L1).
- **L2.** Pulse hazards and scanners faster with nearness where a distance signal exists. Why: Subnautica: Below Zero and Alien: Isolation do. Evidence: strong (L2).
- **L3.** Hold a steady colour while a gadget is active. Why: Jedi: Survivor and Transistor tie colour to the item. Evidence: moderate (L3).
- **L4.** Show health and status as a colour, not a flash. Why: Killzone: Shadow Fall and Resident Evil 4 do. Evidence: moderate for health, weak for poison (L5).
- **L5.** Give time dilation a distinct slow cycle. Why: no other state moves slowly. Evidence: weak, no game precedent (L6).
- **L6.** Return to the default colour when no state is active. Why: Hogwarts Legacy keeps a baseline. Evidence: moderate (L4).
- **L7.** Resolve overlapping states with the order in section 4c. Why: players need one reading at a time. Evidence: weak (L7).
- **L8.** Change colour no more than three times per second, prefer slower, and avoid alternating red and blue strobing. Why: WCAG, Xbox and Game Accessibility Guidelines all use three, and red flashes get a stricter definition. Evidence: strong for the number, weak for applicability because those rules cover screens (L8, L9).
- **L10.** Provide an off switch, a brightness scale and a way to turn flashing off. Why: Sony's system cannot turn the bar off, but developers may. Evidence: strong for in-game off (L10), moderate for the flashing option (section 2.2).

### Speaker

Evidence pointers in this subsection are to `research/lightbar-speaker-options.md` section 5.1 unless named.

- **S1.** Route only allowlisted sounds to the speaker, never the game mix. Why: owner rule. Evidence: strong against routing the mix (S7), our judgement for the allowlist.
- **S2.** Never change the Windows default audio output. Why: plugging in a DualSense often makes it the default and moves the whole mix. Evidence: strong, section 1.2 and (S7).
- **S3.** Start the allowlist with radio, comms and call audio, and band-limit it so it sounds like a device. Why: GTA V, Resident Evil 4, Deathloop, Cyberpunk 2077 and Dead Space do, and Resident Evil 4's call is radio-processed. Evidence: strong for the category (S1), weak for band-limiting (S2).
- **S5.** Add gadget cues and pickup confirmations only when each is short, non-looping and tied to a held or worn device. Why: Returnal scans and Ratchet bolts work so. Evidence: moderate for gadget cues (S3), weak for pickup tuning (S4) and non-looping (S12).
- **S6.** Keep speech-length audio such as logs off the speaker until you have heard it on the controller. Why: voice lines are reported too quiet on PC. Evidence: weak (S5).
- **S7.** Keep weapon fire, spells, footsteps, UI sounds and music off the speaker. Why: owner rule. Evidence: our judgement. Other games route these, so the research does not support the exclusion.
- **S8.** When the speaker is off or unavailable, play the same line in the normal mix. Why: Deathloop's Julianna goes missing with the speaker off. Evidence: moderate (S8).
- **S9.** Give the speaker a master switch and a per-category switch. Why: GTA VI splits its scanner from other speaker audio. Evidence: moderate (S9).
- **S10.** Give the speaker its own volume and ceiling. Why: complaints run both ways. Evidence: moderate (S10).
- **S11.** Default every speaker category to off. Why: the speaker is the owner's last priority. Evidence: our judgement. The research rates the default weak either way (S11).
- **S12.** Require USB for speaker audio, and log it when unavailable. Why: community documents say the audio device exists over USB only. Evidence: moderate (S13).

### Options and accessibility

Evidence pointers in this subsection are to `research/lightbar-speaker-options.md` section 5.3 unless named.

- **O1.** Offer four independent controls with an off value each: trigger strength, vibration strength, light bar brightness, speaker volume. Why: Sony and GTA VI split them so. Evidence: strong (O1).
- **O2.** Offer one switch that turns off all triggers and haptics. Why: AbleGamers warned about joint problems. Evidence: strong (O3).
- **O3.** Apply every setting change live. Why: Vanguard toggles live. Evidence: moderate (O2).
- **O4.** Never let triggers, haptics, light bar or speaker carry information that has no other channel. Why: Xbox guideline 110 requires redundancy. Evidence: strong (O5).
- **O5.** Keep trigger resistance and trigger vibration on separate scales. Why: Doom Eternal separates them. Evidence: moderate, `research/triggers.md` section 5 (R12).
- **O6.** Honour the game's own settings (`bControllerAdaptiveTriggersEnabled`, `bControllerLightBarEnabled`, `bControllerRumbleEnabled`) as well as ours, and treat either one off as off. Why: the player sees two menus. Evidence: our judgement (O6).
- **O7.** Test each strength level by feel so a lower level is lower. Why: one Battlefield 6 report says it was not. Evidence: weak, not re-verified (O4).

## 4. This game

The per-weapon feel the mod adds on top of the game's data (kicks, ramps, cues), with every parameter and its source, is in `docs/trigger-feel.md`.

The game's data was authored on PS5. Trust it for which effect a weapon uses and where. Apply our own scale, cap and release rules on top.

### 4a. Fire mode by trigger

Main fire is assumed to be the right trigger and alternative fire the left. The research and recon do not confirm that mapping. Positions and strengths use Sony's ranges (positions 0 to 9, strengths 0 to 8), documented by the community, not by Sony.

| Fire mode | Right trigger (main fire) | Left trigger (alternative fire) | Trust the game profile? | Limits we add |
|---|---|---|---|---|
| SemiAutomatic | One break with a release, early in the pull (T4). Community mods use a Weapon effect starting at position 2 and ending at 4 to 6 | Light or unmodified (T10) | Yes for effect type. Check the break is early | Strength scale and cap (T12) |
| Automatic | Light feedback at the break, then a per-round vibration (T5). One community mod kicks with vibration at amplitude 7 and frequency 32 for 40 ms, then restores. A tool document advises frequency 40 or less | Light or unmodified | Yes for mode. Not for strength | Cap amplitude and frequency, values ours |
| Burst | One break per burst (T8) | Light or unmodified | Yes | Same cap |
| Charge | Rising ramp, cue at full charge, release on fire (T7) | Light, or the charge input if the game puts it there | Mode yes, slope ours | Cap the top of the ramp |
| BurstCharge | Charge ramp, then one break per burst (T8) | As Charge | Mode only. No shipped precedent | Cap the top of the ramp |
| Melee | Brief swing-length resistance or kick (T9). Community mods use strength 2 to 3 of 8 (Abiotic) and 1 to 3 (Skyrim) | Light or unmodified | Ours. Treat any long profile as suspect | Never hold resistance |
| Disabled | Off | Off | Yes | None |
| Custom | Use the data and log it | Use the data and log it | Data, capped | Same cap and strength scale |

### 4b. Trigger release conditions

| Condition | Action | Covered by game data? | Evidence |
|---|---|---|---|
| Initialisation | Release both | Yes, pause reason `Initialisation` | Strong, T1 |
| Level transition | Release both | Yes, `LevelTransition` | Strong, T1 |
| Game paused | Release both | Yes, `GamePaused` | Strong, T1 |
| Death | Release both, restore on revive | Yes, `Death`. Recon lists `OnPlayerRevive` | Strong, T1 |
| Holster | Release both fire triggers | Yes, `Holster` | Moderate, T3 |
| Reload | Release the fire trigger, restore on end or interrupt | Reason `Reload` and `OnWeaponEndReload` exist. Interrupt handling unverified | Moderate, T3 |
| Empty magazine | Release the fire trigger | No. Needs an ammo signal we do not have | Strong, T2 |
| Menu other than pause, inventory | Release both | Unknown whether `GamePaused` covers it | Strong, T1 |
| Conversation or cutscene | Release both | No signal known. Cutscene is our judgement | Strong for conversation, T1 |
| Controller reconnect | Re-send the current effect | No, handled in the DLL | Weak to moderate, T15 |
| State we cannot classify | Send Off | No | Our judgement, T15 |

### 4c. Light bar

From the game's data: the default colour, the colour per damage type, each state's effect type (Solid, TwoStateCycle, Rainbow), its two colours and cycle duration, and the events (time dilation start and end, player damage, med kit use, hazard change, gadget activated and deactivated). From our design: the priority order, rate limiting, restore-after-flash, fades and brightness.

Priority runs from the top row down. A higher row hides a lower one while it lasts. The order is our judgement, weakly supported (L7).

| Priority | State or event | Presentation | From data | From our design |
|---|---|---|---|---|
| 1 | Player damage | Brief flash in the damage type's colour, then restore the prior state (L1) | Colour per damage type | Flash length and the three-per-second limit |
| 2 | ZyraniumPoisoning | Cycle in the data's colours (L4) | Effect, colours, duration | Overrides rows 3 to 8 |
| 3 | ZyraniumProximity | Cycle in the data's colours. Faster with nearness only if a distance signal exists (L2) | Effect, colours, duration | The distance scaling needs a signal not in the data |
| 4 | MedKit | Short colour, slow fade back, no flash (L4) | Colours | Fade |
| 5 | Tactical time dilation | Slow cycle for the duration of the effect (L5) | Effect, colours, duration | Whether it competes with damage |
| 6 | ShieldProjector | Steady while active, clear on deactivate (L3) | Colour | Equal-rank gadgets: latest activated wins |
| 7 | NRayScanner | Steady while active, clear on deactivate (L3) | Colour | As row 6 |
| 8 | Default | The default colour (L6) | Default colour, and the ini default | Brightness scale and off |

Flash-rate limit: no more than three colour changes per second (L8). A TwoStateCycle changes twice per cycle, so stretch or reject any cycle duration under 0.67 seconds. That arithmetic is ours. Apply the same limit to Rainbow and to damage flashes.

### 4d. Speaker allowlist candidates

Every candidate is off by default (S11). Grades are from section 5.1 of the light bar and speaker file.

| Candidate | Precedent | Evidence | Notes |
|---|---|---|---|
| Radio, comms, holocalls | GTA V and VI, Resident Evil 4, Deathloop, Cyberpunk 2077, Dead Space | Strong | First category. Band-limit it. Fall back to the mix |
| Suit or ship computer cues | Dead Space RIG cues | Moderate | Short cues only |
| Scanner and detector pings (N-ray scanner, hazard detector) | Returnal scan sweeps, Dead Space locator | Moderate | Tie each to the held device |
| Pickup confirmations | Ratchet and Clank bolts, Dead Space pickups | Moderate for category, weak for tuning | Quiet. The owner decides |
| Audio logs and recordings | Killzone: Shadow Fall (search summary only) | Weak | Long speech is the weakest fit |
| Mechanical cue such as an empty-weapon click | Deathloop | Weak | Conflicts with S7. The owner decides |

## 5. Audio-derived haptics

The chain is the research's recommendation for a captured mix. It is untested on this game. The Basis column says which values come from research and which are ours to tune.

| Stage | Starting value | Basis |
|---|---|---|
| 0. Capture | In-process capture of the game's audio | The research assumed process loopback of the whole process. Ours is in-process, and the research does not say whether that gives separate buses |
| 1. State mute | Pause, menu, loading, conversation, 50 ms fade | Ours to tune |
| 2. Stereo width | 0.5 between mono and full stereo | Ours to tune |
| 3. High-pass | 25 Hz, second order | Ours to tune |
| 4. Low-pass | 150 Hz, fourth order, user range 80 to 250 Hz | Ours to tune. A community dongle offers 80 to 400 Hz with 80 as default |
| 5. Envelopes | Fast: attack 1 ms, release 80 ms. Slow: attack 150 ms, release 1.2 s | Fast from a community dongle. Slow ours |
| 6. Onset gain | Gain from the fast to slow ratio, with a sustain floor of 0.3 (user 0 to 1) | Idea from two patents. Values ours |
| 7. Haptic gate | Open at -34 dBFS and at -20 dB re a 10 s rolling peak. Close 6 dB lower. Hold 50 ms | Hold from a patent example. Thresholds ours |
| 8. Strength | User 0 to 150%, default 70%, audio ceiling 0.6 of full scale | Ours to tune |
| 9. Soft clip | x / (1 + abs(x)) | Community dongle |
| 10. Fatigue guard | Rolling 10 s RMS over 0.35 of full scale cuts gain 4 dB over 1 s, recovers over 5 s | Ours, weak |
| 11. Sum with rumble | Rumble ducks the audio path 6 to 9 dB, 5 ms attack, 150 ms release | Principle from Shadows. Values ours |
| 12. Final limiter | 0.98 of full scale | Ours to tune |
| 13. Transport | USB: channels 3 and 4 of a 4-channel 48 kHz device. Bluetooth: decimate by 16 to 3 kHz, 8-bit, report 0x32 | Community reverse engineering. Decimation is safe only because stage 4 removes content above 150 Hz (ours) |

Synthesised rumble starts as follows. Left (heavy) carrier 45 Hz, allowed 34 to 60. Right (light) carrier 100 Hz, allowed 85 to 120. Attack ramp 4 to 5 ms. Minimum pulse 16 ms. Drop input older than 100 ms. Output equals input to the power 0.7. The carrier pairs come from community projects and none was measured against a real DualShock 4. A/B test 34/85, 45/100 and 80/200.

**What must never reach the actuators:**

- Legacy rumble reports while the audio path is active (H6).
- Anything above the cutoff, and drift below 25 Hz.
- The audio path at full level while game rumble plays.
- Audio during pause, menus, loading and conversation (H3).
- Peaks above the 0.6 audio ceiling and the 0.98 final limit.
- A queue backlog older than 40 ms (ours).
- Dialogue as haptics, unless the player opted in. Dialogue in normal play still passes the filter, and the gate and sustain floor only reduce it.

**Rumble priority.** Game rumble always wins. Synthesise it into the same stream, duck the audio path under it, and never hand it to the legacy path while audio is on.

**Latency budget.** No measured figure exists for our pipeline. Tolerance figures range from about 24 ms (search summary only) through 63.5 ms to 88 to 123 ms in a driving study. Audio leading haptics is the less tolerated direction, and our haptics trail the game audio. The one Bluetooth estimate, 35 to 60 ms, is unmeasured. The only limit we set is a 40 ms drop-oldest queue (ours). Measure capture-to-felt-onset with the controller's accelerometer, on USB and Bluetooth, before setting a target.

**Tune by playtest.** Ask these, in order.

| Ask the player | If yes, change |
|---|---|
| Do you feel anything during talk or music? | Lower the sustain floor, raise the gate threshold, lower the cutoff, check state mute |
| Do hits feel like one smear? | Raise the hold, shorten the slow release, raise the onset ratio |
| Does anything feel late, or does it get later? | Check the queue limit, compare USB with Bluetooth, measure |
| Are left and right the same? | Raise the stereo width |
| Is it tiring or numb after a long session? | Lower strength, tighten the fatigue guard |
| Can you tell game rumble from the audio path? | Deepen the duck |
| Can you hear the controller buzz? | Lower the cutoff |
| Are quiet events missing? | Lower the gate, raise strength, lower the curve exponent |

## 6. Defaults and settings

Key names live in `docs/install.md`. A setting marked "not yet" has no key there. Defaults are ours unless the reason says otherwise.

| Setting | Recommended default | Reason | In install.md now |
|---|---|---|---|
| Adaptive triggers on or off | On | Owner's first priority. The player chose to install. Weak evidence (`research/triggers.md` R19) | Yes |
| Trigger strength | Below 1.0, value set at first playtest | Fatigue evidence supports a conservative start. No source gives the value | Yes, default now 1.0 |
| Trigger resistance and vibration scales, separate | Equal to the main strength | Doom Eternal precedent | Not yet |
| Rumble on or off | On | Game rumble is authored | Yes |
| Rumble strength | 1.0, range to 2.0 | The game's own values. Avowed raised its cap to 2.0 | Yes |
| Audio haptics on or off | On once the haptic gate ships, off before | Unfiltered, it buzzes on music and dialogue | Not yet |
| Audio haptics strength | 70%, maximum 150% | Conservative, ours | Not yet |
| Audio haptics detail (cutoff) | 150 Hz, range 80 to 250 | Ours | Not yet |
| Audio haptics sensitivity and sustain | Sustain 0.3, range 0 to 1 | Ours | Not yet |
| Stereo width | 0.5 | Ours | Not yet |
| Speech haptics | Off | Accessibility opt-in in The Last of Us Part I | Not yet |
| All haptics and triggers off | One switch, not engaged | O2 | Not yet |
| Light bar on or off | On | Owner priority. Sony allows developers an in-game off | Not yet |
| Light bar brightness | Full | Players dim for dark rooms. Sony's standard level is Bright | Not yet |
| Light bar flashing on or off | On | Game Accessibility Guidelines advise an option | Not yet |
| Light bar default colour | As in install.md | Existing setting | Yes |
| Speaker master | Off | Owner rule, S11 | Not yet |
| Speaker per category | Each off | Owner rule, S9 | Not yet |
| Speaker volume | Set at first playtest, with a ceiling | Complaints in both directions | Not yet |
| Comms in the normal mix when the speaker is off | On | Nothing is lost (S8) | Not yet |

## 7. Anti-patterns

- **Uniform heavy resistance on a rapid action.** Call of Duty: Black Ops Cold War. Kotaku's writer tired after about an hour and turned it off.
- **Repeated heavy pulls.** Ratchet and Clank: Rift Apart, called painful by one Digital Trends reviewer.
- **No in-game control.** Battlefield 6 on PC points players at the PS5 system setting.
- **Mirroring all audio into the actuators.** Returnal's team dropped it. Elden Ring's menu music gave strong bass in a DSX review.
- **Delay that grows.** DSX audio-to-haptics users report 300 ms growing over an hour.
- **Legacy rumble beside audio haptics.** SDL disables audio haptics whenever rumble is nonzero.
- **The speaker as the only channel.** Deathloop loses Julianna with the speaker off (search summary only).
- **The controller becoming the default audio device.** Documented by Corsair for PC.
- **Speaker with no volume control or too quiet.** GTA VI has no in-game speaker volume. Spider-Man Remastered is reported too quiet.

## 8. What we do not know

**Triggers**
- No shipped game publishes per-weapon values. Every number here is from a mod, a tool or an API definition.
- No measured trigger latency or actuation data with effects on versus off. Competitive-disadvantage claims are assertions.
- Unreal documents trigger positions 1 to 9, the hardware layout is 0 to 9, and the mapping is unknown.
- This game's PS5 trigger behaviour per weapon is undescribed.
- Which physical trigger carries alternative fire in this game. Ours is an assumption.
- Trigger Effect Intensity levels. Sony lists none. Press lists Strong, Medium, Weak, Off, and one source omits Weak.
- Current Steam Input trigger support. Nothing current was found.

**Haptics**
- No measured actuator response curve, resonance or acceleration. The 40 to 100 Hz band and the 55 to 90 Hz resonance claim are single-source.
- No measured USB or Bluetooth haptic latency anywhere.
- No source documents a Sony feature that derives haptics from audio for PS4 games on PS5. The premise is unsupported.
- Carrier frequencies for emulating the two classic motors. Four proposals conflict.
- Whether in-process capture can separate buses, and what its latency is.
- Every value in the chain is untested on this game's mix.

**Light bar and speaker**
- No public Sony guideline for the light bar or speaker.
- The Resident Evil Village health colour in the first version rests on a search summary. It was dropped.
- Photosensitivity standards address screens. Their use for a small light in a dark room is by analogy.
- Speaker driver size and response. Channel layout conflicts: mono on channel 2 or stereo.
- Whether a PC mod can detect headphones.
- How the PS5 system settings behave on PC.
- No light bar or speaker use found for Outer Worlds 1 or 2.

**Options**
- The first version's Battlefield 6 "Weak does not reduce resistance" claim, the EA FC whistle lag claim and the Steam Input Rift Apart claim were not re-verified, so they are not rules here.

## 9. Evidence

The three files were written on 2026-12-11 from web search and a fetch tool. The tool returns an extraction against a question, not the raw page, so "read" means read at extraction level. Some sites returned 403, paywalls or headlines only, and the web archive was blocked. Claims seen only in search summaries are labelled and were not used as evidence. Sony's developer documentation is under NDA. Sources mix primary (developer, Sony, engine, patent, paper), press and community. Most game-level claims are press-level, and most numbers come from community mods or tool presets. No file measured anything on a controller.

- `research/triggers.md`: adaptive triggers. 92 sources.
- `research/haptics.md`: haptics, rumble and audio-derived haptics. 79 sources.
- `research/lightbar-speaker-options.md`: light bar, speaker, options and accessibility. 106 sources.
