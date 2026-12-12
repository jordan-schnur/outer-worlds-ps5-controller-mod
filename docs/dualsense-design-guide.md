# DualSense design guide

Research date: 2026-12-11. Basis labels on every rule: **documented** (a first-party or developer statement), **reported** (press or player reports, often secondhand), **ours** (our judgement; no public evidence either way). Numbers are given only where a public source has them; everything else is ours to tune.

## 1. Summary

The well-regarded implementations treat the controller as a channel for information, not a constant effect. They keep most output at a middle level and save the strongest effects for rare, important moments (Returnal). They give each weapon a distinct trigger feel, and put real function on the trigger only where it saves a button (Returnal's L2 stages, Rift Apart's two-stage weapons). They release the triggers whenever resistance would carry no meaning (empty gun in Deathloop). The badly-regarded ones apply heavy, uniform resistance to a fast, repetitive action (Call of Duty multiplayer), so players turn everything off at system level. Our extra risk is audio-derived haptics: it will buzz on dialogue and music unless gated. For this mod: trust the game's per-weapon data for what it means, apply our own caps for how hard and how long, default the speaker to silent, and give every feature its own scale and off switch.

## 2. Design rules

### Adaptive triggers

1. Release both triggers while paused, in a menu, in a conversation, on a loading screen, and while dead. *Why: resistance with no action behind it is noise; the game already carries `EPausedTriggerReason`.* Basis: ours.
2. Make an empty magazine feel different from a loaded one by releasing the fire trigger. *Deathloop: the trigger goes limp when out of ammo.* Basis: documented ([Deathloop](https://www.playstation.com/en-us/editorial/how-deathloop-harnesses-the-power-of-ps5/)).
3. Put the resistance at the point where the shot fires, not across the whole pull. *Vanguard's team describes four stages (take-up, break, over-travel, reset) with feedback mainly at the break.* Basis: documented ([Vanguard](https://blog.playstation.com/2021/10/25/the-tactile-experience-of-playing-call-of-duty-vanguard-on-ps5/)).
4. Give each weapon type a different feel, but keep the differences few and legible (semi-auto click, automatic rolling pulse, charge ramp). *Insomniac, Deathloop, Cold War all tune per weapon.* Basis: documented.
5. Use a second stage only if the game has a second function for it (half-press aim, alt-fire). *Returnal and Rift Apart's Enforcer and Burst Pistol.* Basis: documented ([Returnal](https://blog.playstation.com/2021/05/13/how-housemarque-created-returnals-immersive-dualsense-controller-effects/), [Rift Apart](https://www.gamesradar.com/au/ratchet-and-clank-rift-apart-uses-dualsense-to-take-each-weapons-unique-personality-even-further)). If this game has none, do not invent one.
6. Keep the aim trigger (L2) light. *Modern Warfare 2 is reported to use light L2 resistance and heavy R2.* Basis: reported.
7. For full-auto fire, use vibration on the trigger and cap its amplitude and frequency range. *Deathloop and Vanguard use rumble or rolling jolts for automatics.* Basis: documented; the cap is ours.
8. Cap total trigger strength below the hardware maximum by default, and scale every effect by one user strength setting. *Fatigue after roughly an hour was the main complaint about Call of Duty.* Basis: reported ([Kotaku](https://kotaku.com/my-hands-don-t-like-ps5-call-of-duty-s-adaptive-trigger-1845670412)); the cap value is ours.
9. Never lock the trigger for longer than a short, game-signalled moment. *Deathloop's jam locks R2 halfway as an event, not a state.* Basis: documented. Our mod has no jam; do not add one.
10. Re-send the effect after any reconnect, and send Off on any state change you cannot classify. *A stuck effect is worse than none.* Basis: ours.

### Haptics and rumble

11. Keep the baseline at a middle level and reserve peak intensity for rare events (explosions, big hits, damage). *Returnal's team says it reserved power for when it was needed.* Basis: documented.
12. Give distinct events distinct signatures (damage versus ambient). *Returnal uses a different tightening sensation for parasite damage.* Basis: documented.
13. Let the game's own rumble events override audio-derived haptics and duck the audio path while they play. *Two sources at once muddies both.* Basis: ours.
14. Never produce continuous output when nothing is happening; silence must be silent. *Constant buzz is the typical audio-to-haptics failure.* Basis: reported.
15. Vibration must stop on pause, death and level transition within one frame of the state change. Basis: ours.

### Light bar

16. Treat the light bar as a status display with few states, and use the game's own colours for them (`LightBarStates`). *Resident Evil Village's health colour is the clearest cited use.* Basis: reported.
17. Keep changes slow (use `TwoStateCycle` periods from the data) and never flash faster than three times a second. *WCAG 2.x criterion 2.3.1 (three-flash threshold); not fetched this session.* Basis: ours.
18. Respect the PS5 "brightness of controller indicators" idea: expose a brightness scale and an off switch. *Sony offers Bright, Medium, Dim system-wide; reported that it cannot be turned fully off there.* Basis: reported.
19. Reset to the configured default colour whenever no state is active. Basis: ours.

### Speaker

20. Route only an allowlist of diegetic sounds to the speaker (radio and comms, a held device, short pickup or UI confirmations if the owner wants them). Never route the game mix. *Owner requirement.* Basis: ours. Examples of the allowlist idea: Spider-Man 2 phone calls ([Twinfinite](https://twinfinite.net/features/top-ways-spider-man-2-uses-dualsense-controller/)), STALKER 2 radio (reported).
21. Default the speaker to off until the player enables a category. *Digital Trends calls the speaker more annoying than useful; the owner ranks it last.* Basis: reported plus ours.
22. Play speaker audio only when the same sound is also audible in the room mix, or is unmistakably a held device. Basis: ours.
23. Never play latency-sensitive cues (gunshots, whistles) on the speaker. *EA FC 26 players report whistle lag.* Basis: reported (single forum post).
24. Expose speaker volume separately from everything else; the PS5 has its own speaker volume. Basis: documented ([Sony support](https://www.playstation.com/en-sk/support/hardware/adjust-general-controller-settings/)).

### Options and accessibility

25. Expose four independent controls: trigger strength, vibration strength, light bar brightness, speaker volume, each with an off value. *Sony exposes the first, second and fourth system-wide; the third differs.* Basis: documented.
26. Make a lower level actually lower. *A Battlefield 6 beta thread reports that "Weak" did not reduce resistance.* Basis: reported (one forum thread). Test each level by feel.
27. Apply setting changes live, without a restart. *Vanguard lets players toggle in the Settings.* Basis: documented.
28. Provide a one-switch "off" for triggers, because players disable them for competitive or fatigue reasons. *AbleGamers' Greg Haynes said triggers can be hard or dangerous for muscle and joint problems.* Basis: reported ([Tom's Guide](https://www.tomsguide.com/news/ps5-dualsense-features-can-be-turned-off-and-thats-a-good-thing)).
29. Honour the game's own settings (`bControllerAdaptiveTriggersEnabled`, `bControllerLightBarEnabled`, `bControllerRumbleEnabled`) as well as ours; either one off means off. Basis: ours.

## 3. This game's situations

Trust the game's `AdaptiveTriggerProfiles` for which mode and which positions a weapon uses, because OEI authored them on PS5 with the weapon in hand. Apply our own strength scale and cap to whatever the data requests, and our own overrides in the states the data does not cover. Parameter ranges below are Sony's as documented by the community (positions 0-9, strengths 0-8); no public values exist for what is "right", so every number stays ours to tune.

| Situation | Behaviour | Trust the game's data? |
|---|---|---|
| `Automatic` | Resistance at break plus vibration while firing; amplitude capped | Mode yes; strength capped by us |
| `SemiAutomatic` | Single click at break (Weapon-type effect) | Yes |
| `Burst` | One break per burst, not per round | Yes |
| `Charge` | Resistance that rises across the pull; release on fire (Returnal: low vibration that rises with recharge) | Mode yes; slope ours |
| `BurstCharge` | Charge ramp, then burst break | Same as above |
| `Melee` | Off or a very light click; no sustained resistance | Ours; heavy melee resistance causes fatigue |
| `Disabled` | Off | Yes |
| `Custom` | Use the data, always under our cap; log it | Data, capped |
| Empty magazine | Release the fire trigger | Ours (Deathloop precedent) |
| Reloading | Release the fire trigger until it completes | Ours |
| Holstered | Off | Ours |
| Paused (`EPausedTriggerReason`) | Off both triggers | Yes, same intent |
| Dead | Off both triggers | Ours |
| Level transition / loading | Off both triggers | Ours |

| Light bar state | Behaviour (all ours, using the game's colours) |
|---|---|
| `MedKit` | Short use; slow fade back; no flash |
| `NRayScanner`, `ShieldProjector` | Steady while the gadget is active; clear on deactivate |
| Tactical time dilation | Slow `TwoStateCycle`; avoid it where it would compete with damage |
| `ZyraniumPoisoning` | Slow cycle in the data's colours; hazard overrides gadget states |
| `ZyraniumProximity` | Steady, changed by distance if the data supports it; no strobe |
| Damage (`DamageLightBarData`) | Brief flash, rate-limited, then restore the previous state |

Priority when states overlap is ours to decide; suggested order is damage, poisoning, proximity, time dilation, gadgets, default.

## 4. Audio-derived haptics

The haptic actuators are voice-coil motors. They reproduce low frequencies well, and speech and most music do not belong there. No public source gave defaults for this problem, so these are our design, not a recipe.

- **Source selection beats filtering.** If we can tap per-bus audio, take only sound effects (weapons, impacts, explosions, footsteps, ambience you want) and exclude dialogue, music and UI. If we can only capture the final mix, expect bleed and lean harder on the next three points.
- **Low-pass the signal.** A third-party DualSense dongle project offers 80, 160, 250 and 400 Hz low-pass options, and sources agree the right cutoff depends on the actuator and taste. Treat the cutoff as a tuning parameter and start at the low end.
- **Gate on onset, not level.** Trigger on a rising edge above a threshold, then follow the envelope down and stop. Sustained mid-level energy (music, voices) never crosses an onset threshold repeatedly, so it stays silent. A noise floor below which output is zero removes constant buzz.
- **Cap duration and rate.** Limit how long one event can drive the motors and how often events retrigger, so a dense soundtrack cannot hold the motors on.
- **Rumble takes priority.** When the game sends its own rumble, duck the audio path (rule 13).
- **Mute on state.** No audio haptics while paused, in menus or conversations, or on loading screens.
- **Latency.** We found no published figures. Measure ours end to end; an effect that arrives late reads as wrong rather than weak.
- **Settings to expose:** audio-haptics strength (separate from rumble), an off switch, and a sensitivity or threshold control. Keep cutoff and gating constants in the config file, not the UI. Defaults are ours to tune; ship them conservative.

## 5. Anti-patterns

- **Uniform heavy resistance on a rapid action**: Call of Duty on PS5 and PC. Players report slower shots and tired fingers and turn it off (Kotaku, PC Gamer headline).
- **Mirroring all audio into rumble**: no source documents a named game; the failure is reported for audio-to-haptics tools in general (unverified, see section 6).
- **A setting that does not scale**: Battlefield 6 "Weak" reportedly stays heavy (forum report).
- **No in-game toggle on PC**: reported for Battlefield 6 on PC, forcing a Steam-level workaround.
- **Everything at maximum**: Returnal's team names this as the thing to avoid.
- **Broken half-press behaviour through a wrapper**: Rift Apart on PC, where Steam Input reportedly breaks the Enforcer's two stages (player reports).
- **Speaker gimmicks and low volume**: reported as annoying (Digital Trends) and as too quiet (Spider-Man Remastered, Steam thread).
- **Battery drain claims**: unproven. A report ties it to Astro Bot's use of triggers, speaker and vibration, but the article says there is no concrete answer.

## 6. Not verified

- Sony's own developer documentation and any GDC talks (the Astro Bot GDC 2025 session is mentioned by a secondary source; its content was not found).
- Public numeric trigger values for particular weapons, and DSX preset values: DSX's store page names no modes or values. The Sony effect types and ranges come from a community reverse-engineering gist; only Off, Feedback, Weapon and Vibration are believed official there, the rest (including Bow, Galloping, Machine) are unofficial.
- Alan Wake 2, Final Fantasy XVI, Ghost of Tsushima, Death Stranding Director's Cut and Cyberpunk semi-auto specifics: nothing reliable found.
- Light bar guidance from Sony; the health-colour example is one article's description.
- Community recommendations for audio-to-haptics filtering: none found; section 4 is our design.
- Trigger Effect Intensity levels: one source lists Strong, Medium, Weak, Off; another lists Strong, Medium, Off. Sony's page does not list levels.
- Many sources are pre-launch or launch-period coverage and may not match current builds.

## 7. Sources

- https://blog.playstation.com/2021/05/13/how-housemarque-created-returnals-immersive-dualsense-controller-effects/ : Returnal L2 stages, haptics, restraint and baseline/spike philosophy.
- https://www.playstation.com/en-us/editorial/how-deathloop-harnesses-the-power-of-ps5/ : Deathloop jam, empty trigger, automatics, accessibility options.
- https://blog.playstation.com/2021/10/25/the-tactile-experience-of-playing-call-of-duty-vanguard-on-ps5/ : four trigger stages, per-weapon weight, live toggle.
- https://www.gamesradar.com/au/ratchet-and-clank-rift-apart-uses-dualsense-to-take-each-weapons-unique-personality-even-further : Rift Apart two-stage weapons and Insomniac's rationale; also reports of PC regressions via Steam Input.
- https://www.playstation.com/en-vn/editorial/how-gran-turismo-7-harnesses-the-power-of-ps5/ : Gran Turismo 7 ABS and tyre-slip description (via search result; not read in full).
- https://kotaku.com/my-hands-don-t-like-ps5-call-of-duty-s-adaptive-trigger-1845670412 : fatigue and slower shots.
- https://www.pcgamer.com/call-of-duty-cold-war-pc-now-supports-ps5-haptic-triggers-but-you-should-probably-turn-it-off : headline only; body not retrievable.
- https://www.playstation.com/en-sk/support/hardware/adjust-general-controller-settings/ : PS5 system settings for speaker volume, vibration, trigger intensity, indicator brightness.
- https://www.tomsguide.com/news/ps5-dualsense-features-can-be-turned-off-and-thats-a-good-thing : Sony said haptics and triggers can be reduced or disabled; AbleGamers concern (secondary).
- https://www.tomsguide.com/opinion/horizon-forbidden-west-has-me-loving-the-ps5-dualsense-again : Horizon bow haptics and "doesn't overdo it" opinion.
- https://twinfinite.net/features/top-ways-spider-man-2-uses-dualsense-controller/ : Spider-Man 2 speaker uses (phone calls, suit sounds).
- https://www.levelup.com/en/news/players-claim-the-ps5-dualsense-battery-drains-faster-could-one-of-2024s-best-games-be-to-blame/ : unconfirmed battery claims.
- https://gist.github.com/Nielk1/6d54cc2c00d2201ccb8c2720ad7538db : trigger effect types, parameters and ranges (community-documented).
- https://store.steampowered.com/app/1812620/DSX/ : DSX feature list; no mode names or values.
- https://github.com/loteran/DS5Dongle : example low-pass options for audio haptics (seen only in a search summary).
- https://www.laptopmag.com/news/ps5-dualsense-gets-more-advanced-support-on-steam-heres-what-works : Steam Input scope and its limits for triggers.
- https://forums.ea.com/discussions/battlefield-6-beta-technical-issues-en/ps5-dualsense-adaptive-triggers-suddenly-get-more-intense-throughout-play-/12426760 : Battlefield 6 intensity complaint (single thread).
