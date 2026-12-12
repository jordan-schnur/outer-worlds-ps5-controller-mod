# Adaptive triggers: evidence base for a DualSense mod for The Outer Worlds 2

Research date: 2026-12-11. Scope: adaptive triggers only. This replaces the trigger section of the first-pass guide (`docs/dualsense-design-guide.md`) as the evidence base; it does not edit it.

## 0. How to read this file, and how it was built

- Source tags: `[S12]` points to the numbered list in section 7. Type tags: **P** = primary (developer, Sony, engine or platform vendor, or the repo's own code), **S** = secondary (press), **C** = community (forum, Reddit-style thread, third-party guide, mod, vendor marketing). "1 src" means only one source supports the claim.
- Rule ratings in section 5: **strong** = several independent sources, at least one primary, no conflict. **moderate** = more than one source or one primary source, or consistent practice across mods. **weak** = one source, or inference from adjacent evidence, or our judgement.
- Method limit that matters. Web pages were read through a fetch tool that answers my extraction questions about the page rather than handing me raw HTML. Where it returned only a headline, a paywall or a 403, I counted the page as not read (listed in section 7.2). GitHub mod source (Control, DOOM 2016, Abiotic Factor, GTA V and RDR2, Skyrim) was read as raw files through the GitHub API, so those numbers are exact. One Apple page came back as the tool's own recollection rather than page text; I discarded it and used Apple's markdown page instead [S70].
- **92 pages were fetched with usable content** (the list in 7.1; about a dozen are thin, marked "thin"). No numeric value in this file is mine. Where nobody publishes a number, the file says so.
- Headline finding about the evidence: nobody publishes shipped per-weapon trigger parameters for any commercial game. Every numeric value below is from a community mod, a tool preset, or an API definition. None is a developer's tuned value.

## 1. Findings by game

Columns: what the trigger does; options the game exposes; sources with type and date. Everything is PS5 unless it says PC.

### 1.1 Shooters

| Game | Weapon or situation | What the trigger does | Options exposed | Sources |
|---|---|---|---|---|
| Returnal | L2, aim then alt-fire | Two stages. Half pull focuses aim and gives a click; resistance engages about halfway and holds the trigger there; pressing through it snaps to the full press and fires the alt-fire. Alt-fire needs recharging; a distinct haptic pulse says when it is ready. | Default trigger behaviour can be changed in settings; what the alternatives are is not stated (1 src). | [S1] P 2021-05-13; [S45] S 2021-04-29; [S46] S 2021-05-04; [S47] S 2021-07-20 |
| Returnal | Sidearm, rapid fire | Sony advises setting R2 to its shortest hardware travel for rapid fire with this weapon (DualSense Edge advice, not game behaviour). | n/a | [S62] P undated |
| Deathloop | L2 aim, R2 fire | Aim trigger conveys weapon weight; firing gives an immediate recoil and discharge. | "Playable without Adaptive Trigger Effect" (off only, no levels). | [S2] P undated; [S3] P 2020-11-23 |
| Deathloop | Automatic, heavy | Automatics rumble in the triggers while firing; heavy weapons give a distinct kickback. | same | [S2] P |
| Deathloop | Empty magazine | Trigger goes limp, no resistance, as a cue to reload or take cover. | same | [S2] P |
| Deathloop | Jam (low-tier weapons) | R2 locks partway through its travel for a brief window; clearing it gives a matching strike. An event, not a state. The PT-6 Spiker (nailgun) resists while aiming and kicks on firing. | same | [S2] P; [S3] P |
| Ratchet & Clank: Rift Apart | Enforcer (shotgun) | R2 half pull fires one barrel, full pull fires both. | Fire Mode: Default, Hold, Toggle (Toggle can latch half or full press). Hold and Toggle are accessibility assists. | [S5] P 2021-05-20; [S6] P undated; [S7] S 2021-05-12 |
| Rift Apart | Burst Pistol | Two resistance stages. First stage: slower, accurate shots. Second stage: faster, less accurate. | same | [S7] S; [S8] S 2021-05-01 |
| Rift Apart | Negatron Collider (charge) | Half R2 charges, full R2 fires; the player can cancel. | Fire Mode Hold and Toggle repeat charge-then-fire. | [S5] P; [S7] S |
| Rift Apart | Slow or low-ammo weapons (Shatterbomb) | Always single fire regardless of Fire Mode. | same | [S5] P |
| Rift Apart | Criticism | A reviewer contrasts it with RE4 and calls it "a little painful to play" because of heavy, repeated pulls (1 src). | none exposed in that review | [S29] S 2023-03-25 |
| Call of Duty: Black Ops Cold War | Per weapon | Treyarch's lead designer says trigger feel and haptics were tuned per individual weapon, with trigger pressure meant to represent a real weapon's. No per-weapon values published. | Adaptive triggers and haptics can be disabled in settings. PC version (July 2021) was added without announcement; the PC options are not confirmed by a page I could read. | [S10] S 2020-11-12 (quotes a GameSpot interview, not read); [S9] S 2020-11-13; [S14] S 2021-07-15 |
| Cold War | Shotguns | One reviewer found strong recoil feedback and praised the weight of heavy weapons such as the RPG. | same | [S11] S 2021-10-26; [S9] S |
| Call of Duty: Vanguard | Trigger pull model | Four stages: take-up, break, over-travel, reset. Adaptive feedback is applied at the break. Reset stops automatic fire and resets the break. | Toggle on or off live in Settings. | [S4] P 2021-10-25 |
| Vanguard | Per weapon class | 1911 moderate tension at the break; M1 Garand noticeably more; LMG strong feedback; SMG and assault rifle fast rolling jolts instead of heavy resistance. Attachments change feedback force and ADS speed. | same | [S4] P |
| Vanguard | ADS (L2) | L2 also has weapon-specific feedback; downsight speed and L2 weight change by weapon so heavy feels heavy. | same | [S4] P |
| Modern Warfare II | L2 and R2 | L2 gives light resistance on aim-down-sights (one reviewer also says L2 pushes back in time with each bullet, which is odd and 1 src). R2 resistance depends on weapon: pistols low, assault rifles much higher; each class and each weapon differs. | Activision says features are optional in Multiplayer and Special Ops and most noticeable in the Campaign. A guide-site "Trigger Effect (PS5)" in-game setting appears only in search summaries (not read). | [S12] S 2022-09-23; [S13] P 2022-10-27 |
| Modern Warfare III, Warzone, BO6/BO7 | any | No source read. Search summaries only. | unverified | see 6.3 |
| Destiny 2 | any | No adaptive trigger use at PS5 launch: a Dec 2020 review says the triggers feel the same as a DualShock. A 2021 Bungie-forum thread is only player wishes, including a user guess that Bungie skipped triggers because they would get in the way in PvP. 2.27 notes (Aug 2021) mention native DualSense on PC but nothing about triggers. Current status unknown. | none known | [S41] S 2020-12-09; [S42] C 2021-09-22; [S43] S 2021-08-25 |
| Borderlands 3 | Per gun | Trigger response varies by gun (no weapon-level detail). Players say it separates shotgun, pistol and sniper feel. | none described | [S40] S 2020-12-01; [S56] C 2020-11-27 |
| Tiny Tina's Wonderlands | any | Nothing found. | | |
| Cyberpunk 2077 (1.5) | Guns | Triggers shift between settings and apply varying pressure; guns need more pressure to aim and fire; pistol, machine gun and shotgun each feel distinct (CDPR lead gameplay designer quoted by email). One hands-on says the shotgun was the strongest resistance he had felt, with a kickback then haptic vibration, a revolver similar but shorter, electric weapons adding extra haptic buzz on top of the same adaptive response. | No trigger options described. The same hands-on reports that triggers and haptics seemed off during the campaign hour he played (1 src, early build). | [S15] S 2022-02-17; [S16] S 2022-02-15 |
| Cyberpunk 2077 | Vehicles | Gear-shift clicks, resistance on accelerate and reverse, collision vibration on the trigger that matches direction. | none described | [S16] S; [S15] S |
| Far Cry 6 | any | No source read. Developer confirmation of adaptive triggers exists only in a search summary. | | 6.3 |
| Resident Evil Village | Empty gun | Pre-release coverage says Sony described triggers not working when the gun is empty (paraphrase of an earlier Sony description, not verified per weapon). | A toggle exists under Options then Controls, per a search summary only. | [S30] S 2020-11-03 |
| Resident Evil 4 (remake) | Weapons | Resistance changes with gun weight (Capcom director). Handgun light, shotgun heavier "heft" on switching; rumble extends to weapon swapping. A second reviewer says tension on the left trigger signals that shotgun and sniper hit harder than a pistol. Praised as strong enough to tell weapons apart without hurting. | none described | [S27] P 2023-03-22; [S28] S 2023-03-30; [S29] S 2023-03-25 |
| Horizon Forbidden West | Bow | Trigger pops when the bow reaches maximum draw; absence of trigger tension signals out of ammo; the Pullcaster tightens as you pull. Per-weapon feel for other bows and slings is not described. | none read | [S31] S 2021-10-25 (restates a PlayStation Blog post) |
| Ghost of Tsushima Director's Cut | Bow | Triggers tighten when drawing the short bow and longbow; reviewer called it a nice effect. | none read | [S48] S 2021-08-19 |
| The Last of Us Part I | Bow | Store copy (search summary only) says the weapons including the bow have trigger resistance and kickback. The accessibility post lists Bow Firing: Hold (hold R2 to draw, release to fire) or Taps; vibration has a 1 to 100 slider with a "Gunshots and Bow" category; no adaptive-trigger option is listed on that page. | Bow Firing Hold or Taps; vibration categories | [S37] P 2022-08-26 |
| DOOM Eternal (PS5 patch) | Combat Shotgun, Chaingun, Ballista | Combat Shotgun full-auto mod: trigger kicks back with each shot. Chaingun energy-shield mod: trigger becomes harder to pull. Ballista Destroyer Blade charge: charge ticks felt as trigger vibration. | Three settings: enable adaptive triggers; enable adaptive trigger resistance; a slider for trigger vibration intensity. Resistance and vibration are separate controls. | [S25] P 2021-06-29 |
| Metro Exodus Enhanced | Tikhar (pneumatic) | R2 pumps air pressure; resistance rises as pressure rises so you feel when it is maxed. Helsing (spring) simulates tension while priming. Reload and jam are conveyed by haptics rather than triggers. | none described | [S24] P 2021-06-17 |
| Control Ultimate | Service Weapon forms | One reviewer calls trigger support "minimal"; says forms have distinct controller feedback but does not attribute it to the triggers. A reader mod assigns L2 and R2 effects by form. | none | [S35] S 2021-02-02; [S80] C |
| Fortnite | Ranged weapons | Two classes. Trigger-pull feedback for weapons that fire once per pull (pistols, SMGs, snipers, assault rifles): resistance of each pull. Sustained feedback for hold weapons (Boom Bow, Minigun): resistance persists with the trigger held fully down. | none described | [S32] P 2020-11-06 |
| Apex Legends | any | Not shipped at the March 2022 PS5 launch; director said he could not confirm when. Later status unknown. | | [S44] S 2022-03-15 |
| Battlefield 2042, Battlefield 6 | any | 2042: nothing read. BF6 (beta, Aug 2025): no in-game adaptive trigger setting; players must use the PS5 system Trigger Effect Intensity, which affects all games. | system level only | [S55] S 2025-08-15; [S54] S 2025-08-08 |
| Hitman 3 | Sniper | Gentle R2 pull reaches a tension point; holding there activates Focus (time slows); pushing past fires with a felt click. Automatics simulate recoil on every bullet; every gun has adaptive triggers and its own haptic profile. | none described | [S33] P 2020-12-08; [S34] S 2020-12-09 |
| STALKER 2 | Per gun | Developer says each gun's tension and recoil on the trigger differ; the Gauss Rifle was tuned toward a realistic trigger feel. | none described | [S39] S 2025-08-26 |
| Ghostwire, Gundam BO2, Kena, Scarlet Nexus | context | Ghostwire: different power types feel different; Gundam BO2: resistance varies by weapon; Kena: trigger resistance tracks staff-to-bow transform and arrow draw. | | [S36] S 2021-05-13 |

### 1.2 RPG shooters and RPGs closest to Outer Worlds 2

| Game | Situation | What the trigger does | Options exposed | Sources |
|---|---|---|---|---|
| The Outer Worlds: Spacer's Choice Edition (same studio, PS5 2023) | Flamethrower | Linear pressure. | None described. | [S18] P 2023-02-27 |
| same | Automatic weapons | Trigger kickback gives a pulse per round fired. | | [S18] P |
| same | Single-shot (sniper, shotgun) | Pressure builds as if squeezing until the pin fires, then resistance lessens. | | [S18] P |
| The Outer Worlds 2 (PS5) | Whole feature | A guide says adaptive triggers ship off by default; enable under Settings, Controls, Adaptive Triggers (1 src). Sony's store listing lists an accessibility option to play without adaptive trigger effects. No review I could read describes per-weapon trigger behaviour. | Toggle (on/off). No intensity levels found. | [S22] C 2025-10-29; [S23] P undated |
| Avowed (PS5) | Melee, spells | Reviewers credit triggers and haptics with making heavy melee and slow spellcasting feel strong; one says the bow resists when drawn and the triggers resist when blocking heavy attacks (1 src). Another review mentions swing vibration only, and does not mention triggers. A guide says triggers are off by default (search summary of a page I could not read). | Not described | [S19] S 2026-03-06; [S20] S 2026-02-24; [S21] S 2026-02-17 |
| The Callisto Protocol | Stun baton (melee) | Tightening resistance conveys each swing's impact, a mid-swing shake for the electric charge, heavier feedback when holding R2 through an upgraded hit. Pistol and shotgun fire felt impactful. | none described | [S38] S 2022-12-05 |
| Skyrim (mod, not a shipped feature) | Melee, bow, spells | See 4.3: the mod uses light constant resistance for axes, maces and staves, GameCube-style for swords and daggers, bow mode for bows. | JSON config per weapon type | [S86] C |

### 1.3 Non-shooter references

| Game | Situation | What the trigger does | Options exposed | Sources |
|---|---|---|---|---|
| Gran Turismo 7 | Brake | Hard braking gives a rhythmic catch and release from ABS, only for cars with ABS or ABS enabled in realism settings. The developer says resistance is cancelled when brakes lock. No throttle effect is described. Tyre slip is haptics, not triggers. | Play without adaptive trigger effects; vibration off; remap | [S26] P undated |
| Astro Bot, Astro's Playroom | any | Astro Bot has 15-plus abilities using triggers and haptics; the page names no trigger effect. Sony's GDC 2025 talk on it is members-only. Players in a 2020 thread rank Astro's Playroom as the best trigger implementation and call several small-scale uses subtle. | none read | [S49] S 2024-09-10; [S50] P 2025; [S56] C 2020-11-27 |
| Demon's Souls, Spider-Man MM, Bugsnax, Sackboy, WRC 9 (player views, 2020) | Bow, web, traps | Low bow resistance praised as subtle and useful for cancelling a shot; some found it odd and said arrows sometimes failed to fire; Spider-Man resistance described as "for the sake of resistance"; Bugsnax clicks praised, its ball-rattle criticised. | per-game strength adjustment suggested by a user; system setting exists | [S56] C |

## 2. Praised and criticised patterns

### 2.1 Praised patterns, with evidence

1. **Restraint, and strength reserved for the biggest moments.** Returnal's team states a power principle: strongest effects only for the biggest threats and weapons [S1 P]. RE4's trigger effects are praised as enough to distinguish weapons but "not so overbearing" they hurt, explicitly contrasted with Rift Apart [S29 S]. Players call low bow resistance in Demon's Souls and the clicks in Bugsnax subtle and good [S56 C].
2. **Trigger effects that carry a function (a second stage or a signal), not decoration.** Returnal aim-then-alt-fire [S1, S45, S46, S47]; Rift Apart half-pull versus full-pull [S5, S7, S8]; Hitman 3's sniper tension point that triggers Focus [S33]. KitGuru's reviewer says the Returnal design made him better at the game and removes a thumb move [S47 S]. VGC calls it an "impressive trick" (GameCube-style trigger) [S45 S].
3. **Pull-through feel instead of constant weight: a break that releases.** OW1's own PS5 port describes single-shot weapons as pressure building to a release [S18 P]. Vanguard puts feedback at the break and says automatics get rolling jolts rather than heavy resistance [S4 P]. Hitman 3 gives a click as the shot fires [S33 P].
4. **State carried by absence.** Empty gun: trigger goes limp (Deathloop) [S2 P]; out of ammo shown as missing bow tension (Horizon) [S31 S]; ABS-cancel on lock-up (GT7) [S26 P]; jam as an R2 lock for a short window [S2, S3 P].
5. **Resistance that rises with a gameplay variable.** Metro's Tikhar pressure and Helsing priming [S24 P]; bow max-draw pop [S31]; Doom Eternal's charge ticks as trigger vibration [S25 P]; Fortnite's sustained feedback on hold weapons [S32 P].
6. **A distinct feel per weapon class, kept to a few legible families.** Vanguard (pistol, rifle, LMG, SMG) [S4], OW1 (flame, automatic, single-shot) [S18], Fortnite (pull versus sustained) [S32], CDPR (pistol, machine gun, shotgun) [S15]. Developers say tuning is per weapon (Treyarch [S10], GSC [S39], IO Interactive [S33]).
7. **An off switch and a strength control that are easy to reach.** Doom Eternal separates "adaptive triggers", "resistance" and a vibration-intensity slider [S25 P]; Vanguard toggles live [S4 P]; Deathloop, GT7, TLOU I and OW2 list an accessibility switch [S2, S26, S37, S23]; Sony offers Strong, Medium, Weak, Off system-wide [S51, S53 S, S54 S].
8. **Heavy melee and spellcasting felt through the triggers is well received in third-person RPGs.** Avowed reviewers credit triggers and haptics for melee and spell weight [S19, S20]; Callisto's baton swings get tightening resistance [S38]. Neither source says how long the resistance lasts or whether the effect is held; both describe a swing.

### 2.2 Criticised patterns, with evidence

1. **Fatigue from heavy resistance on frequent or sustained pulls.** Kotaku: fingers tired about an hour into Cold War multiplayer [S9 S]. Insider Gaming on BF6: painful, strained fingers and cramping [S55 S]. Digital Trends: Rift Apart "a little painful" from repeated heavy pulls [S29 S]. ResetEra posters: heavy launcher pulls got old; a poster with a relative who has joint pain asked for consistent, not variable, resistance [S56 C]. TechRadar on Cold War: a nuisance in multiplayer and Zombies [S11 S]. No source measured how many players or how long.
2. **Competitive disadvantage and delayed shots.** Asserted by Kotaku ("even an added millisecond", [S9]), ResetEra [S56], Clevergaming (resistance "slows you down", no data [S57 C]) and Turtle Beach (vendor with a product to sell, no data [S58 C]). A Joltfly post claims adaptive triggers add latency on PC and that 70 percent of competitive players disable them, with no method, and it contradicts itself [S59 C]. **I found no measured trigger actuation or latency comparison with the effect on versus off.** The only hard evidence adjacent to this is from Sony and Bungie: Bungie's DualSense Edge advice for Marathon says most weapons fire before the trigger reaches full travel and recommends a medium or short stop on R2 for repeated semi-auto shots [S63 P 2026-04-28]; Sony's Edge editorial suggests the shortest R2 travel for rapid fire in Returnal [S62 P].
3. **Players turn the feature off in multiplayer; developers position it as a campaign feature.** Activision calls adaptive triggers optional in Multiplayer and Special Ops and most noticeable in the Campaign [S13 P]. Destiny 2 shipped without them (a user says to avoid PvP interference; that is a guess) [S41, S42]. BF6 players are sent to a system setting [S54, S55].
4. **Resistance that causes missed or odd input.** Demon's Souls bow arrows sometimes not firing; Spider-Man web pull not registering (player posts) [S56 C]. Single-source and unreproduced.
5. **Resistance "for the sake of resistance".** One player on Spider-Man [S56 C]; Control's support called minimal and making it feel inferior [S35 S] (this is a criticism of under-use, not over-use).
6. **Poor option design.** BF6 has no in-game control, only the console system setting [S54, S55]. OW2 PS5 reportedly ships with triggers off and a toggle three menus deep [S22 C, 1 src]; Avowed reportedly the same (search summary only).
7. **Trigger hardware failure reports.** In late 2020 several users on ResetEra and Reddit reported adaptive triggers going loose and acting like ordinary triggers; a spring dislodging is the suspected cause (unconfirmed). Count not given [S60 S 2020-12-29]. I found no wear-rate data, no link to heavy-resistance settings, and nothing newer than late 2020 that I could read. Battery drain is asserted by TechRadar and a guide without measurement [S53, S57].

## 3. Guidance from Sony, engines and tools

### 3.1 Sony (public statements)

- Sony's developer documentation for the trigger API is access-restricted and I could not read it. There is no public Sony design guideline for triggers that I found. Sony's public statements are consumer-facing: PS5 lets players reduce or disable the force of haptics and adaptive triggers [S52 P 2020-10-30]; system settings expose "Vibration Intensity" and "Trigger Effect Intensity" with no levels on Sony's page [S51 P]; guides agree the levels are Strong (default), Medium, Weak, Off [S53, S54, S55].
- Sony's DualSense Edge support page says the L2 and R2 stop sliders have long, medium and short ("shallow") strokes, and that at medium or shallow the trigger effect function does not work [S61 P]. The page does not say whether "short" and "shallow" mean the same setting.
- Sony's Edge editorial: for FIFA and Returnal, set short travel; for GT7, keep full travel and adjust deadzones [S62 P]. Bungie's Marathon advice via Sony: medium R2 stop for repeated semi-auto shots; L2 input range 0 to 70 for ADS immediacy [S63 P].
- Sony GDC 2025 talk on Astro Bot (speaker Masayuki Yamada) covers turning game data into feedback and shows waveforms; its content is members-only and I could not read it. No public Sony statement of "intended use" for triggers beyond product and studio marketing [S50 P].

### 3.2 The trigger effect types

All sources agree on the family; they differ on whether the extra variants are Sony's.

- **Feedback**: resistance from a start position onward. **Weapon**: resistance between a start and an end position, then release. **Vibration**: vibration from a position onward. Variants: **slope** (linear ramp between two positions and strengths), **multi-position feedback** and **multi-position vibration** (one value per zone, 10 zones). These names appear in Apple's GameController API [S70 P], Nielk1's gist [S64 C], Trigger Lab [S76 C], and match the profile enum we found in the game (`Feedback`, `Weapon`, `Vibration`, `SlopeFeedback`, `MultiPositionFeedback`, `MultiPositionVibration`; our own recon, `docs/game-recon.md`).
- Nielk1 says only Off, Feedback, Weapon and Vibration are "100% safe" official modes, with Bow, Galloping and Machine unofficial (they work but may not be exposed by Sony); the slope and multi-position factories are built from Feedback and Vibration, and multi-position vibration "may not perform as expected" [S64 C].
- Combining effects on one trigger at the same time is not supported; Nielk1 suggests switching effects reactively from trigger state [S64 C]. This is how the mods do per-shot kicks: send a short vibration, then restore the weapon effect after a delay (40 ms in the Abiotic mod) [S83 C].

### 3.3 Unreal Engine (public documentation)

- Device Properties include **Trigger Resistance** ("linear resistance to a trigger while it is pressed, between a start and end value"), **Trigger Feedback** and **Trigger Vibration**; these have platform-specific implementations [S69 P, S68 P]. Activation parameters: user id, device id, **Looping**, **Ignore Time Dilation**, **Play While Paused** [S68 P]. Properties have a lifetime that works like a force feedback duration, are evaluated each tick, then reset [S68 P]. Properties can be fired from the Input Device Subsystem, a Force Feedback asset, or a Burst Gameplay Cue [S68 P].
- Resistance property fields (Python API names, with the engine's own spelling): `start_position` ("where the trigger should start providing resistance"), `start_strengh` ("how strong the resistance is"), `end_position`, `end_strengh`, all int32, default 0; **no ranges are documented** [S65 P]. Blueprint UI ranges reportedly cap at 9 for positions and 8 for strengths (a search summary; I did not read the C++ header).
- Feedback data is curve-based: position curve "1-9", strength curve "1-8" [S66 P]. Vibration data: position curve "1-9", amplitude curve, frequency curve, with no ranges or units given for amplitude and frequency [S67 P]. The 1-9 position range here versus 0-9 in Nielk1's hardware layout is unreconciled (see 6.2).
- Audio-based vibration is experimental and PS5-DualSense-only, enabled by `VibrationMode=Advanced` under `[SonyController]` [S69 P].
- Third-party Unreal plugins exist (Project Borealis offers Galloping, Resistance, Weapon and Automatic Gun effects, a Custom Trigger node reading from a Data Table, and console commands `ds.SetTrigL` and `ds.SetTrigR` taking raw 10-byte arrays [S87 C]); a forum thread notes UE 5.2 has the resistance properties but a controller-side driver is still needed on PC [S89 C].

### 3.4 Unity, Wwise, Apple, Steam

- **Unity** Input System 1.9 `DualSenseGamepadHID`: rumble (`SetMotorSpeeds`) and light bar only; no trigger effect API [S71 P].
- **Wwise**: nothing found.
- **Apple GameController** (`GCDualSenseAdaptiveTrigger`): modes off, feedback, weapon, vibration, slope feedback, plus per-position variants; it exposes `armPosition`, `status` and `discretePositionCount`. The page does not state parameter ranges [S70 P]. The existence of an arm-position and status readback matters: a trigger's state can be read, not only set.
- **Steam Input**: at DualSense launch (Nov 2020) Valve's coverage said no word on adaptive triggers [S72 S]; the Steamworks PS4 page documents only a software full-pull threshold [S73 P]. A community list says Steam Input has built-in adaptive trigger effects if the game supports them or the user configures them [S90 C]. **Current Steam Input trigger documentation was not found.** Mods that drive triggers through DSX note Steam Input must be disabled [S85 C, S84 C].

### 3.5 Tools

- DualSenseX (DSX) text/UDP interface: 19 states, ranges in section 4 [S74 C]. dualsensectl documents Linux commands with parameter names, plus an attenuation control (0 to 7) for rumble and trigger vibration [S77 C]. Trigger Lab and reWASD document effects as zones and presets without published numbers [S75 C, S76 C]. A curated list of tools and libraries is at [S90 C].

## 4. Public parameter values

Unit conventions: **position** is a zone, 0 to 9 on a 10-zone travel (about 10 percent of travel per zone; Trigger Lab uses 5 percent steps [S76]). **Strength** and **amplitude** are 0 to 8 (hardware stores 3 bits as value minus one [S64]). **Frequency** is a byte; Nielk1 labels it Hz, but no source verifies the unit. Legacy "simple" effects use 0 to 255 raw bytes and the gist says not to use them. The first rows are definitions; later rows are community choices, which are examples of what people ship, not correct values.

### 4.1 Definitions

| Item | Parameters as published | Range or unit | Type | Source |
|---|---|---|---|---|
| Feedback | position, strength | position 0-9, strength 0-8 (0 = off) | C | [S64] |
| Weapon | start, end, strength | start 2-7, end start+1 to 8, strength 0-8; feels like a wall that releases after the end | C | [S64] |
| Vibration | position, amplitude, frequency | position 0-9, amplitude 0-8, frequency byte | C | [S64] |
| SlopeFeedback | start, end, start strength, end strength | start 0-8, end start+1 to 9, strengths 1-8; strength beyond end holds the end strength | C | [S64] |
| Multi-position feedback | 10 strengths | each 0-8 | C | [S64] |
| Bow (unofficial) | start, end, strength, snap force | start 0-8, end start+1 to 8, strength and snap 0-8; Weapon-like with a snap-back | C | [S64] |
| Galloping (unofficial) | start, end, first foot, second foot, frequency | start 0-8, end up to 9, feet 0-6 and 0-7; only discernible at low frequency | C | [S64] |
| Machine (unofficial) | start, end, amplitude A, amplitude B, frequency, period | amplitudes 0-7; period in tenths of a second | C | [S64] |
| Effect status readback | trigger status nibble | in Weapon: 0 before, 1 in effect, 2 after; in Feedback: 0 before, 1 inside | C | [S64] |
| Hardware readback | R2 and L2 status bytes | low nibble zone 0-9 (idle 0x09); Weapon over zones 4-7 reports about 121 in effect then about 228 when snapped (bench 119-123 and 227-233) | C | [S78] |
| UE Resistance | start position, start strength, end position, end strength | int32, no range documented | P | [S65] |
| UE Feedback | position curve, strength curve | position "1-9", strength "1-8" | P | [S66] |
| UE Vibration | position curve, amplitude curve, frequency curve | position "1-9"; amplitude and frequency undocumented | P | [S67] |
| Apple | `setModeFeedback...`, `setModeWeapon...`, `setModeVibration...`, slope, per-position; `discretePositionCount` | ranges not stated on the page | P | [S70] |
| DSX modes | Resistance (0-9, 0-8); Bow (0-8 x4); Galloping (0-8, 0-9, 0-6, 0-7, 0-255); SemiAutomaticGun (0-7, 0-8, 0-8); AutomaticGun (0-9, 0-8, 0-255); Machine (0-8, 0-9, 0-7, 0-7, 0-255, 0-2); 7-value CustomTriggerValue 0-255 each | DSX recommends 40 or less for the frequency value of Galloping, AutomaticGun and Machine | C | [S74] |
| DSX Skyrim-NG doc of DSX presets | VerySoft, Soft, Medium, Hard, VeryHard, Hardest, Rigid, GameCube ("soft initial press, increasing resistance"), Choppy ("intermittent"); Resistance [start, force]; Bow [start, end, snap start, snap end]; SemiAutomaticGun "click-like" [start, end]; AutomaticGun "rapid resistance pulses" [start, end, frequency]; VibrateTrigger [strength 0-8, frequency 0-255] | strength 0-8, frequency 0-255, positions 0-9 | C | [S86] |
| reWASD / DS4Windows presets as Nielk1 reproduces them (legacy Simple_Weapon bytes) | FullPress (0x90, 0xa0, 0xff); SoftPress (0x70, 0xa0, 0xff); MediumPress (0x45, 0xa0, 0xff); HardPress (0x20, 0xa0, 0xff) | raw 0-255; gist marks these effects as leftovers not to be used | C | [S64] |
| reWASD preset descriptions | Full Press = extra click at end; Soft/Medium/Hard Press = resistance late, middle, almost from the start; Pulse; Choppy = two resistance points; Soft/Medium/Max Rigidity; Half Press; Rifle (frequency); Vibration (frequency, strength) | no numbers published | C | [S75] |
| Trigger Lab | positions and forces in 5 percent steps over 0-100 percent; 10 zones for multi modes | units percent | C | [S76] |
| Hardware attenuation | rumble and trigger vibration attenuation | 0-7 | C | [S77] |
| Sony system setting | Trigger Effect Intensity | Strong (default), Medium, Weak, Off; numeric values unpublished | P/S | [S51], [S53], [S54], [S55] |
| DualSense Edge stops | long, medium, short stroke | no millimetre figures published | P | [S61] |

### 4.2 Reported rates and timings

| Item | Value | Notes | Source |
|---|---|---|---|
| Phantom Blade Zero trigger-request rate | 67 requests over about 1,100 s, roughly 0.06 per second (my arithmetic from the log in the issue) | One user's log, one game; shows effects are sent on state change, not every frame | [S79] C |
| Abiotic mod shot pulse | vibration position 0, amplitude 7, frequency 32 for 40 ms, then the weapon profile is restored | community, AI-assisted, single dev | [S83] C |
| Abiotic mod melee-swing pulse | vibration position 0, amplitude 3, frequency 30 for 40 ms | same | [S83] C |
| Subnautica 2 mod | R2 kick 120 ms on a tool strike; both triggers kick about 220 ms on a collision of 2 m/s or more or any health loss; kick presets 4/8 (soft), 7/8 (default), 8/8 (heavy); kickdown at 98 to 100 percent of travel | author says the mod is AI-generated | [S85] C |
| Measured actuation or input latency with effect on or off | none published | see 2.2 | |

### 4.3 Values in open-source mods (community, approximated; none is a shipped developer value)

Argument order for dualsensectl: `weapon START STOP STRENGTH`, `bow START STOP STRENGTH SNAPFORCE`, `vibration POSITION AMPLITUDE FREQUENCY`, `feedback POSITION STRENGTH`, `machine START STOP STR_A STR_B FREQ PERIOD` [S77].

**Abiotic Factor (UE4SS Lua, right trigger only, left trigger off)** [S83]:

| Item | Right trigger |
|---|---|
| Security pistol, pistol with flashlight | weapon 2 5 4 |
| Pipe pistol | weapon 2 6 6 |
| Scrapshot | weapon 2 6 7 |
| Sniper rifle | weapon 2 5 8 |
| Teleporter, Megalight | weapon 2 5 6, weapon 2 4 5 |
| Crossbow | bow 1 7 4 6 |
| Electrothrower, pest vacuum | vibration 3 2 50, vibration 3 2 40 |
| Power drill, screwdriver | machine 4 9 2 6 35 1, machine 3 9 1 7 2 1 |
| Knife, tech spear | feedback 1 2 |
| Heavy melee | feedback 1 3 |
| Hammer | bow 1 6 3 5 |
| Explosive sledgehammer | bow 1 7 5 8 |
| While reloading, or inventory open | off; restored on reload end or interrupt |
| Controller reconnect | cached effects re-sent (watchdog every 1.5 s) |

**Control Ultimate (DualSensitive, DSX-style names; author has no PS5 and approximated from videos)** [S80]:

| Form | L2 | R2 |
|---|---|---|
| Grip | Choppy | Soft |
| Shatter | Rigid_A {60,71,56,128,195,210,255} | SlopeFeedback {0,5,1,8} |
| Spin | Rigid_A {71,96,128,128,128,128,128} | Vibration {3,4,14} |
| Pierce | Machine {1,8,3,3,184,0} | Pulse_B {238,215,66,120,43,160,215} |
| Charge | Rigid | Rigid_A {209,42,232,192,232,209,232} |
| Surge | Feedback {3,3} | VeryHard |

Triggers are disabled in inner menus and when paused [S80].

**DOOM 2016 (same author and framework; README does not say values come from PS5 hardware)** [S81]. Selected rows, R2 unless marked: pistol L2 Galloping {3,9,1,2,30}, R2 Bow {1,4,3,2}; shotgun Bow {0,4,8,8}; plasma rifle Vibration {0,4,10}; heavy rifle MultiPositionVibration {14,0,1,2,3,4,5,6,7,8,8}; chaingun L2 Vibration {1,10,8}, R2 MultiPositionVibration {11,1,3,5,7,7,8,8,8,8,8}; double barrel R2 SlopeFeedback {0,8,8,1}; chainsaw Machine {1,9,7,7,65,0} with L2 Machine {1,9,1,5,100,0}; rocket launcher Bow {0,3,8,8}; fists Choppy on both.

**DSX Skyrim-NG** [S86]: bow is mode 14 (Bow) with params [0,8,2,8]; axes, maces, staves, two-handers use mode 13 (Resistance) with [0, 1 to 3, 0, 0] (start 0, force 1 to 3 of the 0-9 scale the doc states; shield, torch and bow-bash force 1); swords and daggers use GameCube; spells use mode 11 (pulsing vibration); the crossbow uses Hard. One developer's defaults; a configurator exists.

**GTA V and RDR2 (DSX, C#)** [S82]: no table; formulas. Melee and unarmed: Resistance(start lerped 7 to 4, strength lerped 1 to 4 on L2; start lerped 7 to 3, strength lerped 1 to 8 on R2). Automatic: AutomaticGun(start 0, end lerped 5 to 8 by weapon strength, frequency from fire rate), and the trigger is switched into automatic mode only once the gun actually starts firing. Empty or reloading: R2 Bow(5, 6, 4, 4), and on the last round a one-off recoil effect held for the weapon's time-between-shots. RDR2 mod: gun recoil, degradation, double action and cocking states (the README gives no values).

**Not found:** Elden Ring, Halo, and Cyberpunk mod weapon values. The Cyberpunk DualSenseX mod's config could not be read (download page only) [S17].

## 5. Candidate rules for a first-person RPG shooter

Game fire modes: `Automatic`, `SemiAutomatic`, `Burst`, `Charge`, `BurstCharge`, `Melee`, plus `Disabled` and `Custom`. The game's own data (`AdaptiveTriggerProfiles`, `MainFireProfile`, `AlternativeFireProfile`, pause reasons `GamePaused`, `Holster`, `Reload`, `Death`, `LevelTransition`, `Initialisation`) was authored on PS5; these rules are for what the mod adds or caps on top. Every number below stays ours to tune; no source gives a "right" value.

| # | Candidate rule | Evidence | Rating |
|---|---|---|---|
| R1 | **SemiAutomatic:** use a Weapon-type effect, a single break with a release, and place the break early in the pull rather than at the end. | Single-shot pressure then release in OW1 on PS5 [S18 P]; Vanguard puts feedback at the break [S4 P]; Hitman 3 click on fire [S33 P]; Bungie says most weapons fire before full travel [S63 P]; mods use Weapon start 2, end 4 to 6 [S83 C]. | **strong** for break and release; **weak** for the exact positions |
| R2 | **Automatic:** do not hold heavy resistance; use light feedback at the break plus per-round vibration or kick while firing; cap amplitude and frequency. | OW1 gives a pulse per round [S18 P]; Deathloop rumble while firing [S2 P]; Vanguard "rolling jolts" instead of resistance for SMG and AR [S4 P]; Hitman 3 recoil per bullet [S33 P]; DOOM Eternal full-auto kick per shot [S25 P]; fatigue complaints concentrate on sustained resistance [S9, S11, S55, S29]; DSX advises frequency 40 or less [S74 C]. | **strong** |
| R3 | **Per-shot kick on a trigger is a short vibration burst followed by restoring the base effect** (the hardware cannot layer two effects). | Combining not supported [S64 C]; Abiotic restores after 40 ms [S83 C]; Subnautica kicks 120 to 220 ms [S85 C]. | **moderate** (mechanism strong; timings weak) |
| R4 | **Charge:** a rising resistance ramp (slope feedback) with a felt tick, pop or click at full charge; release when the shot fires. | Metro Tikhar and Helsing [S24 P]; Horizon bow pop at max draw [S31 S]; DOOM Eternal charge ticks [S25 P]; Fortnite sustained feedback [S32 P]; Rift Apart Negatron Collider half-pull charges, full-pull fires [S5, S7]; Returnal haptic pulse at alt-fire ready [S1, S47]; Control mod uses slope [S80 C]. | **strong** for the ramp and the full-charge cue; **weak** for slope numbers |
| R5 | **BurstCharge:** charge ramp, then one break per burst. | No public source describes this fire mode in a shipped game. Built from R1, R4 and the Rift Apart Burst Pistol two-stage design [S7, S8]. | **weak** |
| R6 | **Burst:** one break per burst, not per round; the trigger reset (not a timer) ends the burst. | Vanguard's reset stage stops automatic fire and resets the break [S4 P]. No source describes a burst weapon specifically. | **weak** |
| R7 | **Melee:** short, event-length resistance or a kick tied to the swing; no sustained or held resistance; heavy or charged melee may reuse R4. Keep an independent switch. | Praised for third-person melee and spells [S19, S20 S]; Callisto baton tightening on swing [S38 S]; mods use light, brief profiles (knife feedback 1 2, heavy melee 1 3; Skyrim force 1 to 3) [S83, S86 C]; fatigue arises from repeated heavy pulls [S29, S56]. No source measures melee fatigue. | **moderate** that brief melee resistance is accepted; **weak** on all values. (The first-pass guide said melee should be Off or very light; the evidence supports light and brief, not Off.) |
| R8 | **Empty magazine:** release the fire trigger. | Deathloop limp trigger [S2 P]; Horizon absent tension = out of ammo [S31 S]; RE Village pre-release description [S30 S]. Counter-example: the GTA V mod keeps a light bow effect and a final-round recoil [S82 C]. | **strong** |
| R9 | **Reloading and holstered:** release the fire trigger until reload completes; off when holstered. Game data already carries `Reload` and `Holster` pause reasons. | Abiotic mod turns triggers off for the whole reload and restores on finish or interrupt [S83 C]; RE4 and Metro carry reload feel via haptics rather than triggers [S27 P, S24 P]. | **moderate** |
| R10 | **Pause, menu, conversation, death, level transition:** both triggers off. | Mods all do it [S80, S81, S83, S84 C]; UE exposes "Play While Paused" as an explicit opt-in, so default is off [S68 P]; our own recon found the matching pause reasons. | **strong** |
| R11 | **ADS (L2):** keep it light or leave it unmodified. | MW2 light L2 resistance [S12 S]; Vanguard L2 weight per weapon [S4 P]; RE4 "just enough extra tension" on shotgun and sniper [S29 S]; Bungie suggests shortening L2 range for ADS speed [S63 P]. No source says L2 resistance is liked or disliked in itself. | **moderate** |
| R12 | **Offer a single master off and a strength scale; keep resistance and vibration separate; apply changes live.** | Sony system Strong/Medium/Weak/Off [S51, S53]; DOOM Eternal separate enable, resistance, vibration-intensity slider [S25 P]; Vanguard live toggle [S4 P]; Deathloop, GT7, TLOU I, OW2 have off switches [S2, S26, S37, S23]; BF6 criticised for having none [S54, S55]. | **strong** for the off switch; **moderate** for separate resistance and vibration scales (one primary example) |
| R13 | **Cap resistance magnitude (not only a scale) on any effect that stays active for a held or repeated press.** | Fatigue evidence in 2.2 [S9, S11, S29, S55, S56]; Subnautica mod exposes soft, default, heavy presets at 4, 7 and 8 of 8 [S85 C]. | **moderate** that capping matters; **weak** on where |
| R14 | **Assume some users have DualSense Edge stops set short: do not rely on late-travel positions (7 to 9) as the only cue, and document that effects stop working at medium and shallow stops.** | Sony: effects do not work at medium or shallow stops [S61 P]; Bungie recommends medium stop for semi-auto [S63 P]; Sony suggests minimum R2 travel for Returnal rapid fire [S62 P]. | **moderate** |
| R15 | **Never let the trigger cause a missed shot:** keep the game's own firing threshold reachable, and treat locked or very heavy states as rare, short and game-signalled. | Deathloop's jam is a deliberate event [S2, S3 P]; player reports of arrows or web pulls failing to register [S56 C, 1 src]; a Stellar Blade report that fire needed the trigger to report "snapped" [S78 C, 1 src, PC only, different game]. | **weak** (risk we cannot verify for this game) |
| R16 | **Send effects on state change, dedupe identical effects, and re-send after a reconnect.** | Phantom Blade log about 0.06 per second [S79 C]; Abiotic mod event-driven with a reconnect watchdog [S83 C]; openpuck test suite that a repeated effect is not replayed [S78 C]. | **weak** to **moderate** |
| R17 | **Signal readiness with a brief trigger pulse rather than a HUD-only cue where a second stage or recharge exists.** | Returnal [S1 P, S47 S]; Rift Apart haptics for ready-to-fire [S6 P]. | **moderate** |
| R18 | **Keep per-class families few:** flame/hold, automatic, single-shot, charge; tune per weapon only inside a family. | OW1 three families [S18 P]; Fortnite two families [S32 P]; Vanguard four classes [S4 P]; Treyarch and GSC per-weapon tuning claims [S10, S39 S]. | **moderate** |
| R19 | **Default for a mod users install deliberately: on at a conservative strength.** | The only evidence on defaults is that OW2 on PS5 reportedly ships off [S22 C, 1 src] and Activision frames triggers as campaign-first [S13 P]. | **weak** (a product choice, not an evidence finding) |

## 6. Conflicts and unverified items

### 6.1 Where sources disagree

- **Returnal: which stage fires.** Primary [S1] and VGC [S45] say a half pull on L2 is precise aim and a full pull is alt-fire. Android Central says a half pull "aims down sights and fires the gun normally" [S46]; KitGuru says L2 handles primary and secondary fire by force [S47]. Both look like loose wording (the PlayStation Blog does not say R2 or L2, and in the game R2 is the main fire as I understand it, but no page I read states that). Treat Returnal's L2 as aim-then-alt-fire and do not draw a conclusion about the fire button.
- **Returnal option.** Android Central says trigger behaviour can be changed in settings [S46]; I could not see what the options are.
- **Which trigger carries the extra weight in RE4.** Kotaku says weapon switching adds heft with no side; Digital Trends says the left trigger adds tension for shotgun and sniper [S28, S29]. Capcom's quote does not name a trigger [S27].
- **Cyberpunk campaign.** CDPR and Kotaku describe full trigger behaviour [S15]; MP1st reports triggers and haptics seemed absent in the first campaign hour [S16]. Different builds and hours; not resolved.
- **Intensity levels.** The first-pass guide listed one source with Strong, Medium, Off and another with Strong, Medium, Weak, Off. Four sources I read all give Strong, Medium, Weak, Off [S53, S54, S55 and the first-pass sources], and Sony's page lists no levels [S51].
- **Trigger Lab and other tool pages conflict internally.** The generic "adaptive trigger test" page gives two different travel figures for Weapon and Bow modes and a 15-second auto-release that no other source mentions [S92]; I did not use it for any number.
- **Edge stops: "shallow" versus "short"** in Sony's wording [S61].
- **UE position range 1-9 versus hardware 0-9** [S66, S67 versus S64]. Unknown whether UE maps one to the other with an offset.
- **Melee.** The first-pass guide says to keep melee off or near-off; Avowed, Callisto and the Skyrim mod show light melee resistance in shipped or modded games [S19, S38, S86]. No fatigue data either way.

### 6.2 Could not verify (searched, found nothing reliable, or only a summary)

- **No measured actuation or latency data** comparing trigger effects on and off, in any form. No clicks-per-second test. All competitive-disadvantage claims in 2.2 are assertions; the one latency-adjacent claim I could read (Joltfly) is internally contradictory [S59].
- **No wear-rate or failure-rate data**, and nothing linking failures to heavy settings; only the 2020 spring reports [S60]. The iFixit repair guides appeared only in a search summary.
- **No Sony developer documentation of trigger design guidance**, and no content from the Astro Bot GDC talk [S50].
- **No shipped-game per-weapon values** anywhere. Mod values are approximations (the Control mod says it was built from videos [S80]; the Subnautica mod says it was AI-generated [S85]; the Abiotic mod says AI helped [S83]).
- **Current Steam Input trigger support** and **Wwise** support: nothing found [S72, S73].
- **Elden Ring, Halo, Forza** mods: search found none with weapon values. Cyberpunk mod config: not readable [S17].
- **Games with no readable source:** Tiny Tina's Wonderlands; Far Cry 6 weapon behaviour; Battlefield 2042 (not used at launch per a search summary only); Apex current status; Modern Warfare III, Warzone, and the 2024 to 2026 Call of Duty games; Destiny 2 after 2021; the Outer Worlds 2 per-weapon trigger behaviour on PS5 (no review describes it).
- **Seen only in search summaries, not in a page I read:** the Avowed "off by default" claim (Gaming Nexus page returned 403); RE Village Options toggle; Cold War PC toggle and intensity slider (PC Gamer page body truncated); Phantom Blade Zero's in-game Weak, Medium, Strong with a hidden Off (Nexus page 403); Hitman 3 PlayStation Universe's Fortnite "disadvantage" review line; Doom Eternal community reports of per-weapon differences; Sony Edge-stop claims from retailer pages.
- **First-pass claims I could not re-verify:** Tom's Guide's AbleGamers remark and Sony statement (page truncated; the Sony statement is separately confirmed by [S52]); Tom's Guide's Horizon "doesn't overdo it" opinion (page truncated); PC Gamer's Cold War PC article body; the EA forum thread claiming Battlefield 6 "Weak" did not reduce resistance (403); GamesRadar's Rift Apart article (truncated; the Rift Apart facts are separately confirmed by [S5, S6, S7, S8]).

## 7. Sources

### 7.1 Sources read

Format: ID, URL, type, date, what it supports. "thin" = little usable content.

**Developer, Sony and platform pages (P)**

- S1. https://blog.playstation.com/2021/05/13/how-housemarque-created-returnals-immersive-dualsense-controller-effects/ | P | 2021-05-13 | Returnal: two-stage trigger, alt-fire recharge, three-goal haptics philosophy (immersion, communication, power).
- S2. https://www.playstation.com/en-us/editorial/how-deathloop-harnesses-the-power-of-ps5/ | P | undated | Deathloop: weight on aim, automatic rumble, heavy kickback, empty trigger limp, R2 jam lock, off option.
- S3. https://blog.playstation.com/?p=343900 | P | 2020-11-23 (updated 2023-09-21) | Deathloop blog by Bethesda: jam halfway, PT-6 Spiker aiming resistance.
- S4. https://blog.playstation.com/2021/10/25/the-tactile-experience-of-playing-call-of-duty-vanguard-on-ps5/ | P | 2021-10-25 | Vanguard: four trigger stages, per-class feel, ADS feedback, attachments, live toggle.
- S5. https://sonyinteractive.com/en/news/blog/inside-the-accessibility-features-of-ratchet-clank-rift-apart/ | P | 2021-05-20 | Rift Apart Fire Mode options, Enforcer half or full press, Negatron Collider.
- S6. https://playstation.com/en-ph/editorial/how-ps5-helped-make-ratchet-and-clank-rift-apart-possible | P | undated | Insomniac quotes on triggers as a new behaviour channel; partial press fires one barrel.
- S18. https://blog.playstation.com/2023/02/27/how-obsidian-is-enhancing-the-outer-worlds-spacers-choice-edition-for-ps5-out-march-7/ | P | 2023-02-27 | Same studio: flamethrower, automatic and single-shot trigger behaviour.
- S23. https://store.playstation.com/en-us/concept/10011796 | P | undated | Outer Worlds 2 PS5 listing: vibration and an accessibility option for playing without adaptive trigger effects (the fetch tool said the support line was implied rather than stated).
- S24. https://blog.playstation.com/2021/06/17/metro-exodus-on-ps5-recoil-reloads-resistance-and-realism/ | P | 2021-06-17 | Metro: Tikhar and Helsing resistance; haptics for reload and jam.
- S25. https://slayersclub.bethesda.net/en-US/article/doom-eternal-next-gen-update-6-release-notes | P | 2021-06-29 | DOOM Eternal PS5 trigger settings and examples.
- S26. https://www.playstation.com/en-vn/editorial/how-gran-turismo-7-harnesses-the-power-of-ps5/ | P | undated | GT7: ABS rhythm, lock-up cancels resistance, accessibility options.
- S27. https://blog.playstation.com/?p=377367 | P | 2023-03-22 | RE4: resistance changes with gun weight; speaker; light bar.
- S32. https://blog.playstation.com/?p=343217 | P | 2020-11-06 | Fortnite: trigger-pull and sustained feedback.
- S33. https://blog.playstation.com/?p=344378 | P | 2020-12-08 | Hitman 3: sniper tension point and Focus, automatic recoil, per-gun profiles.
- S37. https://blog.playstation.com/2022/08/26/the-last-of-us-part-i-full-list-of-accessibility-features/ | P | 2022-08-26 | TLOU I: Bow Firing, vibration categories.
- S13. https://blog.playstation.com/2022/10/27/call-of-duty-modern-warfare-ii-launches-october-28-heres-all-the-intel-playstation-players-need-to-know/ | P | 2022-10-27 | MW II: weight by weapon; optional in MP and Special Ops.
- S50. https://gdcvault.com/play/1035347/Feel-the-World-The-DualSense | P | GDC 2025 | Astro Bot talk description; content members-only.
- S51. https://www.playstation.com/en-sk/support/hardware/adjust-general-controller-settings/ | P | undated | System Vibration Intensity and Trigger Effect Intensity; no levels listed.
- S61. https://www.playstation.com/en-id/support/hardware/personalize-edge-controller/ | P | undated | Edge stop sliders; effects do not work at medium or shallow.
- S62. https://www.playstation.com/en-id/editorial/how-dualsense-edge-can-raise-your-game/ | P | undated | Edge advice: short travel for Returnal rapid fire, FIFA, God of War.
- S63. https://blog.playstation.com/?p=417975 | P | 2026-04-28 | Bungie Marathon Edge advice: medium or short R2 stop; L2 range 0-70.
- S65. https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/DeviceTriggerTriggerResistanceData | P | undated | UE Resistance property fields; no ranges.
- S66. https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/DeviceTriggerFeedbackData | P | undated | UE Feedback: position 1-9, strength 1-8.
- S67. https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/DeviceTriggerTriggerVibrationData | P | undated | UE Vibration: position 1-9; amplitude and frequency curves.
- S68. https://dev.epicgames.com/documentation/unreal-engine/device-properties-in-unreal-engine?lang=en-US | P | undated | UE device properties, activation parameters, platform notes.
- S69. https://dev.epicgames.com/documentation/en-us/unreal-engine/force-feedback-in-unreal-engine | P | undated | UE trigger resistance, vibration, feedback; experimental audio vibration.
- S70. https://developer.apple.com/documentation/gamecontroller/gcdualsenseadaptivetrigger.md | P | undated | Apple adaptive trigger API: modes, readback.
- S71. https://docs.unity3d.com/Packages/com.unity.inputsystem@1.9/api/UnityEngine.InputSystem.DualShock.DualSenseGamepadHID.html | P | undated | Unity: no trigger effect API.
- S73. https://partner.steamgames.com/doc/features/steam_controller/device/ps4_controller | P | undated | Steamworks PS4 page: software full-pull threshold; nothing on DualSense triggers (thin).
- S52. https://www.psu.com/news/ps5-dualsense-haptic-feedback-and-adaptive-triggers-can-be-disabled/ | S (reports Sony) | 2020-10-30 | Sony: reduce or disable haptics and triggers.

**Press (S)**

- S7. https://www.consolecreatures.com/how-insomniac-games-designed-ratchet-clank-rift-apart/ | S | 2021-05-12 | Rift Apart: Burst Pistol two stages, Enforcer, Negatron Collider, Insomniac quotes.
- S8. https://screenrant.com/ratchet-clank-rift-apart-dualsense-trigger-haptic-feedback/ | S | 2021-05-01 | Burst Pistol half pull versus full pull (thin).
- S9. https://kotaku.com/my-hands-don-t-like-ps5-call-of-duty-s-adaptive-trigger-1845670412 | S | 2020-11-13 | Cold War fatigue and speed complaint.
- S10. https://www.kitguru.net/gaming/mustafa-mahmoud/every-weapon-in-black-ops-cold-war-is-tuned-differently-for-dualsense | S | 2020-11-12 | Cold War per-weapon tuning, Tony Flame quotes.
- S11. https://techradar.com/news/call-of-duty-vanguard-ps5-dualsense-support-is-coming-but-we-have-concerns | S | 2021-10-26 | Cold War features a nuisance in MP and Zombies; shotgun feedback.
- S12. https://gamerant.com/call-of-duty-modern-warfare-2-ps5-dualsense-well-used/ | S | 2022-09-23 | MW II beta trigger behaviour.
- S14. https://www.kitguru.net/desktop-pc/mustafa-mahmoud/black-ops-cold-war-gets-adaptive-trigger-support-on-pc/ | S | 2021-07-15 | Cold War PC support added unannounced (thin).
- S15. https://kotaku.com/cyberpunk-2077-ps5-dualsense-adaptive-triggers-haptics-1848555973 | S | 2022-02-17 | Cyberpunk triggers, CDPR quote.
- S16. https://mp1st.com/features/cyberpunk-2077-ps5-dualsense-features-are-some-of-the-best-weve-seen-yet | S | 2022-02-15 | Cyberpunk shotgun, revolver, vehicles; campaign absence.
- S19. https://www.techradar.com/gaming/avowed-ps5-review | S | 2026-03-06 | Avowed PS5: triggers and haptics for melee and spells.
- S20. https://gamersdignity.com/game-reviews/avowed-ps5-review-2026/ | S | 2026-02-24 | Avowed: bow draw and block resistance (1 src).
- S21. https://noisypixel.net/avowed-ps5-review-godlike-focused-fantasy-rpg/ | S | 2026-02-17 | Avowed swing vibration, no trigger mention.
- S28. https://kotaku.com/resident-evil-4-remake-adaptive-triggers-ps5-dualsense-1850281414 | S | 2023-03-30 | RE4 handgun light, shotgun heft, weapon switching.
- S29. https://digitaltrends.com/gaming/resident-evil-4-dualsense-controller | S | 2023-03-25 | RE4 restraint praised; Rift Apart called painful.
- S30. https://www.siliconera.com/resident-evil-village-ps5-features-dualsense-haptic-feedback/ | S | 2020-11-03 | RE Village pre-release: empty gun, general triggers.
- S31. https://gamingbolt.com/?p=497552 | S | 2021-10-25 | Horizon: bow pop, ammo absence, Pullcaster.
- S34. https://www.notebookcheck.net/Hitman-3-s-DualSense-haptics-gets-a-PlayStation-Blog-update-with-the-killer-feature-introducing-variable-trigger-resistance.508574.0.html | S | 2020-12-09 | Hitman 3 per-gun trigger resistance.
- S35. https://androidcentral.com/does-dualsense-change-game-control-ps5-not-really | S | 2021-02-02 | Control: minimal trigger support.
- S36. https://www.gameinformer.com/2021/05/13/ps5-game-developers-reveal-upcoming-dualsense-features | S | 2021-05-13 | Ghostwire, Gundam, Kena, Scarlet Nexus trigger uses.
- S38. https://www.techradar.com/features/the-ps5-controller-adds-an-extra-layer-to-the-callisto-protocols-brutal-violence | S | 2022-12-05 | Callisto melee trigger tightening.
- S39. https://www.techradar.com/gaming/stalker-2-dev-details-new-enhancements-for-the-ps5-version-including-making-the-most-of-the-integrated-speaker-on-the-dualsense-and-the-controllers-adaptive-triggers-which-can-mimic-specific-weapon-triggers | S | 2025-08-26 | STALKER 2 developer on per-gun tension and recoil.
- S40. https://hardcoregamer.com/reviews/review-borderlands-3-ps5/393160/ | S | 2020-12-01 | BL3: response varies by gun.
- S41. https://www.pushsquare.com/reviews/ps5/destiny_2 | S | 2020-12-09 | Destiny 2 PS5: no adaptive trigger use.
- S43. https://www.psu.com/news/destiny-2-update-2-27-adds-native-dualsense-pc-support-changes-to-abilities-activities-amor-and-more/ | S | 2021-08-25 | Destiny 2.27 PC DualSense, no trigger detail (thin).
- S44. https://www.theloadout.com/apex-legends/ps5-upgrade-dualsense | S | 2022-03-15 | Apex DualSense not at launch.
- S45. https://www.videogameschronicle.com/review/returnal/ | S | 2021-04-29 | Returnal L2 halfway lock, alt-fire.
- S46. https://www.androidcentral.com/returnal-ps5-dualsense-showcase | S | 2021-05-04 | Returnal aim and alt-fire; configurable.
- S47. https://www.kitguru.net/gaming/mustafa-mahmoud/kitguru-games-returnal-and-the-power-of-the-dualsense/ | S | 2021-07-20 | Returnal alt-fire design and ready tap; competitive argument noted.
- S48. https://www.laptopmag.com/reviews/ghost-of-tsushima-directors-cut | S | 2021-08-19 | Ghost of Tsushima bow tightening (thin).
- S49. https://noisypixel.net/astro-bot-behind-the-scenes-dualsense-features/ | S | 2024-09-10 | Astro Bot abilities use triggers (thin).
- S53. https://www.techradar.com/how-to/how-to-turn-off-ps5-adaptive-triggers-and-haptic-feedback | S | 2023-03-30 | System levels and menu path.
- S54. https://www.dbltap.com/guides/ps5-dualsense-turn-off-adaptive-triggers | S | 2025-08-08 | BF6 system-level setting; competitive claim.
- S55. https://insider-gaming.com/how-to-turn-off-adaptive-triggers-battlefield-6/ | S | 2025-08-15 | BF6 no in-game setting; fatigue.
- S60. https://www.notebookcheck.net/Game-changing-PlayStation-5-DualSense-controller-s-adaptive-triggers-reportedly-suffering-from-malfunctioning-springs.512385.0.html | S | 2020-12-29 | Trigger failure reports.
- S72. https://www.laptopmag.com/au/news/ps5-dualsense-gets-more-advanced-support-on-steam-heres-what-works | S | 2020-11-23 | Steam Input at launch: no trigger support.

**Community, guides, vendors and code (C)**

- S22. https://www.gameshedge.com/the-outer-worlds-2-beginners-guide/ | C | 2025-10-29 | OW2 PS5 triggers off by default; menu path (1 src).
- S42. https://www.bungie.net/en/Forums/Post/259725726 | C | 2021-09-22 | Destiny 2 forum wishes and a guess about PvP.
- S56. https://www.resetera.com/threads/i-kind-of-dont-like-the-adaptive-triggers-on-the-dualsense.334112/page-3 | C | 2020-11-27 | Player complaints and praise on triggers.
- S57. https://clevergaming.nl/en/adaptive-triggers/ | C | undated | Advice and claims, no data.
- S58. https://www.turtlebeach.com/blog/do-third-party-controllers-support-ps5-adaptive-triggers | C (vendor) | 2026-08-07 | Competitive claim, no data.
- S59. https://joltfly.com/disable-dualsense-adaptive-triggers-pc-crush-input-lag/ | C | 2025-12-20 | Latency claim with no measurement.
- S64. https://gist.github.com/Nielk1/6d54cc2c00d2201ccb8c2720ad7538db | C | revision 6, 2021-2022 | Effect types, byte layouts, parameter ranges, official versus unofficial, status nibble.
- S74. https://github.com/Paliverse/DualSenseX | C | undated | DSX trigger states and parameter ranges.
- S75. https://help.rewasd.com/basic-functions/dualsense-adaptive-triggers.html | C | undated | reWASD preset descriptions, no numbers.
- S76. https://github.com/LordVicky/OpenDS5/wiki/Trigger-Lab | C | undated | Zone and percent model; modes.
- S77. https://github.com/nowrep/dualsensectl (README via GitHub API) | C | undated | CLI parameter names; attenuation 0-7.
- S78. https://github.com/ripps818/openpuck/pull/19 | C | undated | Trigger status bytes; Weapon status values; Stellar Blade dependency.
- S79. https://github.com/LedyBacer/ProsperoLight/issues/77 | C | undated | Games sending trigger requests; request rate for Phantom Blade.
- S80. https://github.com/tpetsas/control-dualsense-mod (README and `src/DualsenseMod.cpp`) | C | undated | Control per-form values, approximated from videos.
- S81. https://github.com/tpetsas/doom-2016-dualsense-mod (README and `src/DualsenseMod.cpp`) | C | undated | DOOM 2016 per-weapon values.
- S82. https://github.com/tommargar/DualSense4Rockstar (README, `Main_GTAV.cs`, `Main_RDR2.cs`) | C | undated | GTA V and RDR2 formulas.
- S83. https://github.com/Guru1-228/AbioticHaptics (README, `main.lua`, `dualsense.py`) | C | undated | Abiotic Factor per-weapon values and reload and pause handling.
- S84. https://github.com/DecreasedPower/RE4RDualSenseAdaptiveTriggers | C | undated | RE4R mod using the game's own profiles; empty and reload not described.
- S85. https://github.com/danik546783/Subnautica2-DualSense-Mod | C | undated | Subnautica 2 mod: kick presets, timings, thresholds.
- S86. https://github.com/dvize/DSXSkyrim-NG (config JSON and `DSXSkyrimConfigDocumentation.html`) | C | undated | Skyrim per-weapon-type settings; DSX mode parameter table.
- S87. https://github.com/ProjectBorealis/Unreal-Dualsense/blob/master/README.md | C | undated | Unreal plugin effect types; raw 10-byte commands.
- S88. https://forums.unrealengine.com/t/ps5-dualsense-adaptive-triggers-on-pc/230753 | C | 2021, reply 2024-11 | DSX text-file approach in Unreal (thin).
- S89. https://forums.unrealengine.com/t/native-dualsense-support-now-that-5-2-supports-trigger-feedback/1247215 | C | undated | UE 5.2 trigger feedback needs an external driver on PC (thin).
- S90. https://github.com/eVenent/Awesome-Adaptive-Triggers | C | undated | Index of tools and libraries (thin).
- S91. https://github.com/Ohjurot/DualSense-Windows | C | undated | Windows library with "3 types of effects" (thin; no detail on the page).
- S17. https://vgtimes.com/games/cyberpunk-2077/files/47576-dualsense-adaptive-trigger-effects.html | C | 2022-03-27 | Cyberpunk DSX mod: about 40 weapons, vehicle RPM vibration; no values.
- S92. https://mygamepadtester.com/adaptive-trigger-test | C | undated | Unreliable (conflicting numbers); not used for any value.

### 7.2 Attempted but not retrieved, and the route tried

- GamesRadar (Cold War adaptive triggers video, Rift Apart personality, "PS5 devs" and "DualSense sounds like magic", Sniper Elite 5): headline only; tried the AU, UK and bare URLs. Rift Apart content came from S5 to S8 instead.
- PC Gamer (Cold War PC, "PS5 controller full Steam Input API support"): headline only, tried AU and bare URLs.
- GameSpot Vanguard and Tom's Guide (Hitman 3, "dualsense features can be turned off", "controllers reportedly breaking"): 403 or truncated. Replaced by S33, S34, S52, S60 where possible.
- Nexus Mods (Control mod 108, Cyberpunk 4156, Skyrim 66165, Phantom Blade Zero 463), Dot Esports (Fortnite, BF6), EA forums (BF6, BF2042, Apex), Gaming Nexus Avowed, Gfinity, X post on DualSense latency (402), Hawxtech Steam Input guide, PCGamingWiki, PSU Rift Apart, TrueTrophies, GameFAQs: 403 or paywall.
- Web Archive: blocked for this tool, so no archive routes were possible.
- Sony developer documentation, Wwise, Steamworks input trigger pages: not located or restricted.


## Trigger status (added for T29)

The input report carries each trigger's state. Offsets are in the common block (the report after its id; USB byte +1, Bluetooth +2):

| Offset | Meaning | Sources |
|---|---|---|
| 41 | R2: high nibble effect status, low nibble the zone (0-9) of the trigger motor; 0x09 idle | DualSense-Windows `DS5_Input.cpp` (`rightTriggerFeedback = hidInBuffer[0x29]`, marked experimental); openpuck `docs/DUALSENSE_HAPTICS.md` section 10 (measured, USB) |
| 42 | L2, the same | same (`leftTriggerFeedback = hidInBuffer[0x2A]`) |
| 47 | active effect kinds, R2 low nibble, L2 high: 0 none, 1 feedback, 2 weapon, 3 vibration | openpuck only |

Values (openpuck, one pad over USB): a Weapon effect over zones 4-7 reports status 0 before its zone, 1 from raw about 121, 2 from about 228, and holds 2 until the trigger is let back out past the start. Feedback reports 1 under load. The zone follows the trigger and rests at the effect's start zone; on release it steps back about one zone per 10 ms. Zone boundaries against the analog value fit raw = 36z - 25, so zone 8 and 9 edges lie past 255. SDL (`SDL_hidapi_ps5.c`) and Linux (`hid-playstation.c`) do not define these bytes: both treat that part of the report as unknown. Nielk1's gist could not be read for this note, so its status values are unconfirmed here.
