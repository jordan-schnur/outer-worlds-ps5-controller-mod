# Haptics and rumble research (deep pass)

Research date: 2026-12-11. Scope: haptic output and rumble only (voice-coil actuators, classic two-motor rumble, audio-derived haptics). Replaces the thin haptics section of `docs/dualsense-design-guide.md` (not edited).

How to read this file:

- `[S12]` points to the numbered source list in section 8. Section 8 separates pages that were actually opened and read from pages that failed to load or were seen only as search snippets. Nothing from the second group is used as evidence unless it is labelled "snippet only".
- Source type: **P** = primary (developer, platform holder, tool maker, patent, paper), **S** = secondary (press), **C** = community (forums, hobby projects, reviews).
- Rating of rules in section 6: **strong** = several independent sources or a primary source that states it directly; **moderate** = one primary source, or several weaker ones that agree; **weak** = our inference, or one community source.
- "Single source" marks a claim that rests on one page.
- Our own judgement is always labelled **OURS**. Starting parameter values are OURS unless a source is cited for the number.
- Tool caveat: pages were read through a fetch tool that summarises each page against a prompt, so a "read" page is read at extraction level, not word for word. Where a fetch returned only a headline or navigation, the page is listed as not retrieved.

## 0. Headline findings

1. **Mirroring the game mix into the actuators was tried by the Returnal audio team and did not work.** They first treated haptics as another speaker set and found the response was not the same as for sound effects [S2]. Every authored implementation we found (Returnal, Saros, Assassin's Creed Shadows, Ghost of Yotei, God of War Ragnarok) builds haptics per asset, using a tool or an aux bus to reshape a source sound, then pans, limits and ducks them [S2, S3, S4, S5, S6]. Our captured-mix approach is the unusual one, and it needs the compensating logic below.
2. **Classic rumble and the audio-haptic path compete for the same actuators.** SDL sets a bit that disables audio haptics whenever rumble is nonzero [S62]; a macOS implementer found a legacy-rumble flag locks the actuators and makes the audio channels ignored [S52]; another project describes the firmware holding the motors for the rumble duration plus 150 ms [S41]. Three independent sources agree. Our rumble must be synthesised into the haptic stream, not sent through the legacy path, if the two are to mix.
3. **Useful haptic content sits low.** A Sony-side sound designer puts most haptic content at about 40 to 100 Hz and warns higher frequencies make the controller audibly resonate [S6]; Interhaptics' DualSense passband is 20 to 500 Hz [S27]; the community dongle offers 80 to 400 Hz low-pass options with 80 Hz as default [S37, S38]. No measured actuator response curve was found.
4. **No source documents a Sony system feature that derives haptics from audio for PS4 games on PS5.** The two sources that describe the PS4-compatibility change say it simulates the DualShock 4 motors [S24, S25]. Sony's audio-to-haptics work is a developer-time authoring tool, described only through press coverage of a 2020 report [S23]. The premise in our brief is not supported by what we found.
5. **Audio-tactile timing tolerance is tens of milliseconds, and audio leading haptics is the less tolerated direction.** Reported thresholds range from about 24 ms (Adelstein 2003, search-snippet abstract only) to 63.5 ms mean (a 2020 vibrotactile threshold study) to 88 to 123 ms (a driving study) [S86 snippet, S71, S74]. The only published DualSense BT latency figure is an unmeasured estimate of 35 to 60 ms [S40]. Measured USB/BT haptic latency does not exist in public.

## 1. How authored haptics are designed, by game

Table columns: what categories get haptics; how it is authored; budget, restraint and deliberate omissions. Every cell carries its source. Games with no usable coverage are listed after the table.

| Game | Categories that get haptics | Authoring method | Budget, restraint, omissions | Sources (type) |
|---|---|---|---|---|
| Astro's Playroom (2020) | Surface traversal (ball suit); weather and surface choices were made partly by how they felt | Haptics built from sound waveform data, translated to vibration; audio designers joined much earlier in development; level content (weather, surfaces) chosen partly by how it felt | Doucet says design should not be bent just to showcase the controller, citing Miles Morales as more sparing | [S9] P, [S10] S, [S11] S (waveform claim is single source: Digital Trends quoting Doucet) |
| Astro Bot (2024) | Per-surface footsteps: stone gives alternating left/right light rumble, moss finer and softer, tall grass heavier, water irregular jolts, metal weak ringing aftershock, ice small long vibration; punches vary by target (tree heavy, flower light) on the punching side; giant-form stomps heavy; small-form impacts directional; umbrella raindrops | Not described publicly. GDC 2025 talk abstract says in-game data is extracted and turned into feedback with custom tools, and shows waveforms next to footage | Reviewer notes light vs heavy mapping by material. Talk content not retrieved | [S12] P (abstract only), [S13] S (Japanese review, reviewer's impressions, not dev statements) |
| Returnal (2021) | Rain, weapon alt-fire ready pulse, dash direction weighting, landing strength, parasite damage as a distinct tightening feel, pickup taps, cinematics | Procedural synths at runtime tuned in play; granular textures (short-attack grains, random pitch and amplitude) for rain/sand; a kick-drum-like pulse at the controller's resonant frequency; in some cases the sound effect itself is sent to the haptic output; cinematic haptics laid out in a DAW. First tried treating haptics as a secondary speaker set; that failed | Most feedback at a middle baseline so peaks surprise; haptics work only when sight, sound and feel agree; identical pulses feel different by context; hard to design offline. Created from scratch, not by mirroring the mix | [S1] P, [S2] P |
| Saros (2026) | Low-ammo warning (RTPC switches between frequency assets), player abilities, cinematics, a nightclub kick drum routed from a music stem to a haptics aux bus | Each sound designer authors haptics in their sound pass from the start; bespoke assets targeting responsive frequencies; some derived from audio via aux bus | Frame accuracy between audio and feedback matters; a fatigue system tracks loud transient activity over time and mutes fatiguing elements; the team says some of the best gains were subtle | [S3] P |
| Ratchet & Clank: Rift Apart (2021) | Weapon charge complete, timed explosives nearby, buzzes, shudders, clicks, rift proximity texture, per-weapon feel | Not described. Director says haptics are layered as a new feedback channel | Range from punchy to subtle hums; can signal danger with no on-screen indicator. (An earlier search summary attributed haptics quotes to the audio lead; the fetched page does not contain them) | [S14] P |
| Spider-Man: Miles Morales (2020) / Spider-Man 2 (2023) | Spider-Man 2 wing-wind: loop that randomly shifts between left and right grips for turbulence; web-shoot trigger resistance; Miles Morales: directional enemy attacks, combat impact | Spider-Man 2: audio first; sound design done, then a sound designer did the haptic programming. Foley built from gloves with rubber balls on fabrics for the sound layer | Miles Morales described as using the controller more sparingly than Playroom (press, via Doucet comment) | [S18] S (interview via MobileSyrup), [S11] S |
| Demon's Souls (2020) | Blows landed, spells, guard force from bosses, metal-on-metal block, simple actions like pulling a lever | Not described | Moore frames haptics as a combination of visual, audio and tactile that confirms hits and parries | [S22] S |
| Ghost of Tsushima DC / Ghost of Yotei | Yotei: haptics owned by the audio team; sword play uses higher frequencies for ring; adaptive triggers and haptics conflicts fixed by working with combat/systems teams | Four methods, all used: bespoke DAW design (synth or EQ'd elements of the source), a real-time haptic synth (used less), and sending an existing sound to an aux bus then processing and EQ-ing it. Matching the envelope of the source sound is called one of the most important parts. Polish pass made from captured gameplay in Reaper | Golden range roughly 40 to 100 Hz; higher frequencies make the controller resonate audibly. Haptics only felt right in the last months | [S6] P |
| Horizon Forbidden West (2022) | Only a press impression: no haptics on walking and running, water strokes modulate, subtle enough not to break immersion | Not described | Reviewer judged it restrained. Pre-release studio talk about stealth grass not retrieved | [S80] snippet only, not read |
| God of War Ragnarok (2022) | Blade and axe return, item pickups, Mimir, Ratatoskr's individual footsteps; feedback on the side of the hand Kratos uses; a tracker field marked whether each gameplay moment needed haptics | Sound Design Lead for UI and Haptics sets the vision as feel what Kratos feels. Authoring method not stated | Haptics give much finer detail than rumble. No numbers | [S4] P |
| The Last of Us Part I (2022) | Dialogue as an accessibility option for deaf and hard-of-hearing players | Began as a prototype and was popular in playtests | Intent is conveying how a line is delivered (emphasis), used with subtitles. This is a deliberate speech-to-haptics feature, which is the opposite of the "dialogue bleed" failure | [S16] S |
| Gran Turismo 7 (2022) | Ribbed kerb on the contacting side, bumps, tyre slip building into grip loss | Not described | Per-car differences are only in the trigger (ABS), not stated for haptics | [S15] P (unattributed marketing text) |
| Final Fantasy XVI (2023) | Cutscene sound effects converted into haptic data (air movement) | "Converted sound effects to haptic data": the clearest public statement of audio-derived haptics in a shipped game, scoped to cutscenes | Triggers deliberately not pushed hard | [S17] S (director's blog post via Wccftech) |
| Call of Duty Vanguard / Black Ops Cold War | Nearby fire through cover, heavy explosions, combat chaos; Cold War weapons "tuned individually" | Not described | Vanguard lets players toggle in settings; no stated budget | [S19] P, [S21] S |
| Deathloop (2021) | Each weapon has a haptic response from loading a round to firing; hacking, doors, switches, blinking, health recovery each have distinct patterns; cutscenes | Not described | Options to disable vibration and trigger effects separately | [S20] P |
| Assassin's Creed Shadows (2025) | UI, grass rustle, raindrops, parry, guard break, shockwaves, rope stretch, water or snow resistance, heartbeats; cinematics only for the three characters whose perspective it is | Sony's Vibration Designer reshapes existing sound effects into haptic waveforms; Wwise Tone Generator (sine and noise) for custom ones; layered. Most assets pan between left and right by emitter position; team studied about a dozen PS5 games first | Much less room for simultaneous haptics than for sound; dedicated frequency ranges per category (swings vs impacts); strict playback limits; auto-ducking by priority. Debug trick: hold the controller to the ear | [S5] P |
| Death Stranding DC on PC | Rain feedback reported working | Not described; reported to need the controller's audio device enabled and Steam Input disabled | Single forum thread | [S51] C |

Not covered by any usable source: Cyberpunk 2077 (only a launch-era review snippet that praised weapon haptics; a different reviewer reported haptics off in the campaign [S81 snippet only]), Alan Wake 2 (interview mentions intent only, snippet only), Death Stranding Director's Cut design, Spider-Man Miles Morales design, Ghost of Tsushima Director's Cut design, Metro Exodus Enhanced (title read only). No first-person RPG with detailed haptic coverage was found. The closest first-person analogues are Deathloop [S20] and the Call of Duty entries [S19, S21].

What the table says about categories, intensity and omissions:

- **Categories that get authored haptics:** weapon fire and state (per weapon), impacts and damage (with direction), traversal surface (Astro Bot, Ratatoskr's steps), environment and weather (rain, wind, snow resistance), gadget and pickup events, UI, cinematics. Footsteps by surface appear in Astro Bot [S13] and God of War Ragnarok's small creature steps [S4]; Horizon's walking apparently has none [S80 snippet].
- **Intensity budget:** a mid-level baseline with rare peaks (Returnal [S1]); fatigue-limiting systems (Saros [S3]); strict playback limits, frequency lanes and priority ducking (Shadows [S5]); whitespace and avoiding continuous effects in Meta's and Apple's guidance [S28, S30].
- **Deliberately left out:** emotion conveyed by haptics alone without matching sound and sight (Returnal [S2]); overlapping haptics, because they feel unpleasant on the controller more readily than sounds overlap [S5]; haptics for actions with no visual or audio cause [S28]; footsteps on a normal walk in Horizon (reviewer only [S80]).

## 2. Actuators and perception: facts with numbers

### 2.1 What we know about the hardware

| Fact | Value | Source (type) | Notes |
|---|---|---|---|
| Actuator type | Voice-coil actuators, one per grip | [S53] C, [S6] P (calls them coil actuators) | A "Foster voice coil, wave springs" teardown claim appeared only in snippets of iFixit and EE World, which did not load. Not used as evidence |
| USB audio layout | 4-channel, 48 kHz device; channels 3 and 4 drive left and right grip actuators; channels 1 and 2 feed headphone jack and the mono speaker | [S53] C, [S54] C, [S37] C | Three independent community projects agree. Windows games find the endpoint by name; see [S50], [S51] |
| Bluetooth haptics | Report ID 0x32, 141 bytes, CRC-32, 64 stereo unsigned 8-bit samples at 3000 Hz, one report every about 10.67 ms | [S40] C, [S39] C, [S41] C, [S53] C | Reverse-engineered, not Sony documentation. Bluetooth has no audio device |
| Output level in 8-bit BT | Soft clip at plus or minus 108 up to 100% strength, full plus or minus 127 above, with a peak limiter | [S41] C | Single source |
| Frequency response claim | 10 Hz to 20 kHz with a dip near 1 kHz | [S6] P (Pete Reed, unverified by him) | Single source, no measurement |
| "Golden" content range | roughly 40 to 100 Hz | [S6] P | Single source |
| Interhaptics device passband | 20 to 500 Hz for DualSense (iPhone 65 to 300 Hz) | [S27] P | Design-tool preset, not a measurement |
| Dongle low-pass presets | 80, 160, 250, 400 Hz; accepts 20 to 400 Hz; default 80 | [S37] C, [S38] C | The page also describes 80 Hz as heavy bass and 400 Hz as maximum detail |
| Claimed resonance | about 55 to 90 Hz | [S52] C | No measurement on the page. Treat as unverified |
| Returnal pulse | A kick-drum-like pulse at the controller's resonant frequency gives maximum shaking | [S2] P | The frequency is not stated |
| Audible at high frequency | Higher frequencies make the controller audibly resonate | [S6] P | Single source. A repair-thread snippet also reports audible whine, hardware-wear related [S82 snippet only] |
| Motor emulation inertia | After a full-strength classic-rumble step, accelerometer jitter took about 0.5 s to settle | [S54] C | Measured with the controller's own accelerometer by the author |
| Firmware hold after classic rumble | Motors held for the rumble duration plus 150 ms before a zero report returns them to the stream | [S41] C | Single source |

No source gave a measured resonance frequency, frequency-response plot, maximum acceleration or distortion figure for the DualSense actuators. The two engineering sources that would (Actronika teardown, IMEKO accelerometer study) failed to load; see section 7.

### 2.2 Perceptual facts that matter

| Fact | Value | Source (type) | Notes |
|---|---|---|---|
| Minimum duration to feel a tone rather than a pulse | median 25 to 30 ms at 40, 80, 150, 250, 300, 590 Hz; 1 to 17 cycles depending on frequency | [S72] P (Scientific Reports 2025, 35 participants) | Implication: events shorter than about 25 ms read as clicks; longer ones start to read as a vibration |
| Adaptation | 8 minutes of 251 Hz mechanical vibration raised detection thresholds for 251 Hz more than for 51 Hz; adaptation judged mainly peripheral (skin and receptors) | [S73] P (J Neurophysiol 2015) | Timescale is minutes, not seconds. Quantity of threshold shift not extracted |
| Frequency sensitivity of the fingertip | Peak sensitivity near 250 Hz within a roughly 65 to 400 Hz range; flat sensitivity 10 to 65 Hz | Snippet only (Springer/Verrillo and Gescheider material, not opened) | Not used as evidence. Marked unverified |
| Back-to-back transients | In one Apple test four taps were reported as three; the first "ghost" tap was not felt | [S30] P | Transcript, single source. Suggests transients need spacing |
| Sync matters | Apple's team says audio and haptics need not play the same signal, but must play in the same tempo; matching all three senses creates the illusion | [S30] P | |
| Whitespace | Short pauses where the skin can rest make haptics more impactful; avoid continuous effects | [S28] P | Qualitative, no numbers |
| Continuous loud sounds convert badly | 14 of 15 participants disliked vibrations generated from continuous loud noises such as helicopters or chainsaws; rhythmic distinct sounds (typing, clapping, alerts) matched well | [S34] P (CHI 2026) | Device was a voice-coil actuator held between thumb and finger, not a controller |
| Touch temporal resolution (gap detection) | Not found | none | Do not invent. 25 to 30 ms minimum tone duration [S72] is the nearest relevant number |

### 2.3 Design guidance on signal shape (cross-platform)

- **Transient versus continuous:** Apple's Core Haptics talk defines a transient as a sharp, compact event like a tap or strike and a continuous event as lasting a chosen time; sharpness and intensity are the two controls; high sharpness feels crisp and mechanical [S30]. Meta's best-practices page gives the whitespace and restraint advice [S28]; the mapping of one-shot sounds to crisp transients with clean start and stop, loops to seamless continuation, and zero-amplitude gaps between moments comes from a search snippet of Meta's Haptics Studio sample page, which was not opened (snippet only, see S91).
- **Audio-to-haptic tools reshape rather than copy:** Meta Haptics Studio exposes gain, envelope resolution, sensitivity (how many emphasis points are added at fast energy changes), envelope reduction, an analysis frequency window, and a frequency mapping range [S29]. Interhaptics exposes transient detection, amplitude threshold, frequency threshold and a passband [S27]. No default values were published for either.
- **Auto-analysis over-detects:** the Meta sample refined a clip from 46 amplitude keyframes to 32 by hand, per the same unopened snippet (S91).
- **Apple's own warning:** too much feedback overwhelms; add haptics only when they give clear value [S30].

## 3. Audio-derived haptics: what exists, what goes wrong, techniques and parameters

### 3.1 What exists

| Item | What it does | Source (type, date) |
|---|---|---|
| Sony developer tooling | A haptic waveform design environment plus a method that almost automatically generates vibration patterns from sound effects (a 2020 Sony report as relayed by press; a neural-network method is claimed by secondary outlets). Shipped games name "Sony's Vibration Designer" as an essential converter of existing SFX into haptic waveforms | [S23] S (2020-08-31); Shadows [S5] P |
| Nintendo HD Rumble | Nintendo's toolkit can turn any sound effect into HD rumble that follows the wave pattern (from one small studio's description) | [S35] S (about 2018), [S36] S (2019-02-04) |
| Interhaptics / Razer Haptic Composer | Audio-to-haptics with DualSense support as a design-time tool | [S26] P (2022-11-29), [S27] P |
| Meta Haptics Studio | Audio analysis into amplitude and frequency envelopes with emphasis points | [S29] P |
| FFXVI | Cutscene sound effects converted to haptic data | [S17] S (2023) |
| DSX (paid, Windows) | "Audio to haptics" and "rumble to haptics" modes; audio taken from a chosen source; Bluetooth audio/haptics is a beta in a paid add-on; Steam reviews on the add-on are Mixed (48% positive of 664) | [S43], [S44], [S45], [S42] |
| DS5Dongle (Raspberry Pi Pico 2 W) | System audio over USB (a stereo sound card at 48 kHz) into a low-pass filter, envelope follower and soft clipper; decimates 48 kHz to 3 kHz | [S37] C, [S38] C |
| DSZ (hobby tool) | WASAPI loopback of any output device, high-pass and low-pass, gain; rumble-to-haptics conversion; stream only takes the actuators while something needs them | [S41] C |
| DualSenseY v2 | "Audio To Haptics" built on a miniaudio engine; open issue asking for a low-pass filter in audio passthrough (2026-06-21) | [S55], [S56], [S57] C |
| SAxense | Linux proof of concept that sends 3000 Hz two-channel 8-bit PCM to the BT haptic report; author warns of delays of up to a couple of seconds in rare cases with PipeWire loopback capture | [S39] C, [S40] C |
| Fancy Haptics (Steam, free) | Converts whatever the PC plays into vibration; modes Vibrate, Balanced, Sound; can restrict to one app (excluding voice chat); tone presets Immersion, Flat, Vocal; 5-band EQ; DualSense styles Haptics or Rumble; for DualSense triggers also vibrate with audio; 88% positive of 26 reviews | [S46] C |
| LiveHaptics (Steam Controller mod, 2026) | Captures system audio and applies gain, bass and limiter before sending stereo haptic data; selectable capture device | [S47] S (2026-09-10) |
| Godot Audio Haptics, UE plugins | Route a muted audio bus or submix to the actuators | [S59] C, [S60] C |
| macOS tool (Core Audio process tap) | Per-process tap of a game or Wine process, then a filter chain (see 3.3) | [S52] C |
| PC games that support the DualSense natively | Drive haptics through the controller's USB audio endpoint by name. Examples reported: Death Stranding DC, Days Gone, Metro Exodus Enhanced (title only) | [S51], [S50] C |
| Sony PS4-on-PS5 compatibility | Rumble is simulated to feel like the DualShock 4 motors; no source says it is audio-derived | [S24] S (2021-04-16), [S25] S (2021-04-19) |

Whether PC native ports author haptics or derive them: no source stated it. The Windows route is "the game plays audio to the DualSense audio endpoint," which says nothing about how the audio was made. The PS5 versions of those games used authored haptics per section 1.

Steam Input: Valve made DualSense official in the Steam Input API on 2020-11-23, with rumble and "some haptics" in progress and no adaptive triggers at that time [S64]. Players report that native-haptics PC games need Steam Input disabled for that title [S50, S51] (user reports only). DS4Windows: a BT latency page documents controller output modes [S69]; no DS4Windows documentation of rumble mapping was retrieved, so claims about it are in section 7.

### 3.2 What goes wrong (reports)

| Problem | Evidence | Type |
|---|---|---|
| Music and dialogue bleed | Elden Ring main menu music produced strong bass-like vibrations in a DSX review, while in play most music is muted and weapon sounds translate to sharp haptics; author warns it may overstimulate. Reviewer of a Days Gone setup said the approach only sends audio through the motors and called it unpleasant (single post, later softened) | [S42] C, [S50] C |
| Mirroring the mix was found not to work by a dev team | Returnal audio team: first treated haptics as a secondary speaker set; did not produce the same response as sound effects; confusing without matching audio and visuals | [S2] P |
| Continuous loud noise converts badly | 14 of 15 raters disliked it | [S34] P |
| Latency that grows over a session | DSX users report about 1 second (USB, 1000 Hz) and about 300 ms growing over an hour; restarting haptics fixes it temporarily; one user got "mostly gone" after disabling CPU efficiency mode for the process; another said no. Cause unconfirmed | [S48] C (2024-03-25 to 2024-07-22) |
| Weak output with 3D headphone modes or headphones plugged into the controller | One DSX/Days Gone user | [S50] C |
| Loss of distinct events | Not found as a player report. The design-side version is overlapping haptics sounding worse than overlapping sounds [S5] | [S5] P |
| Overstimulation, "may be overstimulating for some" | DSX review | [S42] C |
| Rumble and audio haptics conflict | Legacy rumble report flags lock the actuators out of the audio path | [S52], [S62], [S41] |
| Output delivered to the wrong channels | A plain stereo file played to the controller goes to headphone/speaker channels, not the actuators; use a 4-channel mapping | [S53] C |
| Full-band game audio "muddy" and DC drift wastes excursion | One implementer's claim, no measurement | [S52] C |
| Bluetooth rougher and later than USB | Designer-tool README says 8-bit 3 kHz BT haptics can feel rougher and lag behind USB | [S53] C |
| Quality perception in the market | DSX add-on Mixed reviews; Fancy Haptics 88% positive from only 26 reviews. Reasons for each not extracted | [S44] C, [S46] C |

No player-report corpus on "loss of distinct rumble events" or "constant buzz" under a specific tool was found. The buzz complaint is inferred from the Elden Ring example and design-side warnings.

### 3.3 Every concrete technique and parameter found

All values are as published; none are validated for the Outer Worlds 2 mix.

| Technique | Parameter values | Source (type) | Evidence note |
|---|---|---|---|
| Low-pass filter | 80, 160, 250, 400 Hz presets; free range 20 to 400 Hz; default 80 Hz | [S37] C, [S38] C | Community dongle; "80 = heavy bass, 400 = maximum detail" |
| Passband | 20 to 500 Hz (DualSense) | [S27] P | Interhaptics tool preset |
| High-pass | cutoff 12 to 120 Hz (exact value not shown) to remove DC and sub-audible drift | [S52] C | Single source |
| High-pass in a research baseline | 10 Hz high-pass and 250 Hz Butterworth band-pass (order 4, Q 1.0), plus octave down-shifted copies | [S34] P (describes Okazaki et al. method as used) | Rendered at 8 kHz for a Haptuator |
| Low-shelf bass boost | centred at 68 Hz, gain not given, aimed at claimed 55 to 90 Hz resonance | [S52] C | Single source, unverified resonance |
| Envelope follower (dongle) | attack 1 ms, release 80 ms | [S37] C | Single source |
| Envelope follower (TI patent) | instantaneous attack; release decay factor 0.99 per sample at 48 kS/s, about a 2 ms time constant | [S31] P | A patent example for a 175 Hz LRA |
| Noise gate (macOS tool) | per-sample smoothing coefficients attack 0.08, release 0.002, equal to about 0.25 ms and 10.4 ms at 48 kHz (a reader's conversion); threshold not shown | [S52] C | Conversion is the commenter's |
| Onset detection | short FFT per window, magnitudes low-pass filtered, per-bin gradient summed, compared with a threshold; separate envelope path with its own threshold | [S31] P | Thresholds not numeric in the patent (4 to 64 sample windows at 48 kS/s example) |
| Shut-off hold | haptics stop when the envelope stays below the threshold for 50 ms (example) | [S31] P | |
| Envelope cleaning | values below 0.1 or 0.2 (0 to 1 scale) zeroed; or a "haptic silence" percentile of 30, 40, 50 or 60% of sorted envelope values | [S32] P (Immersion, withdrawn EP) | Per-clip normalisation, not streaming |
| Event windows | PSD windows under 100 ms | [S32] P | |
| LRA carrier | envelope multiplied by 125, 150, 175 or 200 Hz | [S32] P, [S31] P (175 Hz) | For narrow-band LRAs, not voice coils |
| Band-splitting | three bands; crossovers about 300 to 1000 Hz and 3500 to 5000 Hz; down-sample to about 128 Hz envelopes | [S33] P (Immersion, expired) | Targets ERM and LRA phones |
| Per-band event detection | medium band compares a long-term average with a short-term value from a 5 Hz Butterworth low-pass; events start on an upward crossing; high band long-term average 50 ms; low band analysis window about 31 ms | [S33] P | The long-term versus short-term ratio is the transferable idea |
| Event rate controls | user-defined events per second with iterative clipping; minimum separation between events 50 ms; event duration 100 to 250 ms by band; ERM motors about 4 events per second | [S33] P | |
| Low-frequency priority | low-band events take priority over high-band events in overlaps | [S33] P | |
| Perceptual compensation | attenuate 60 Hz content about 40 dB before segmentation to mimic ear sensitivity; ignore under 200 Hz for phone speakers | [S33] P | Tuned for speaker-like output, not for a voice coil. Not directly applicable |
| Soft clipper | x / (1 + abs(x)), about six multiply-adds per sample | [S37] C | |
| Soft clipper (macOS) | 0.92 times tanh of the input after input gain | [S52] C | |
| Limiter and boost | peak limiter; boost above 100% lifts faint effects that 8-bit samples round away; output range plus or minus 108 soft-clipped, plus or minus 127 above 100% | [S41] C | |
| Gain | intensity 0 to 200%, default 100%; global haptics gain 1.0 to 2.0 | [S37] C, [S38] C | |
| Decimation | 48 kHz to 3 kHz by fixed 1-in-16, no resampler; earlier resampling delayed the BT poll loop and caused controller input lag under sustained audio, fixed in v0.7.2 | [S37] C | |
| Stream gating | the stream takes the actuators only while something needs them; speaker stream returns to haptics 5 seconds after sound stops | [S41] C | |
| Packet size vs latency | haptics PCM buffer 16 to 128 bytes per BT packet, default 32; lower is less latency, higher is smoother | [S37] C, [S38] C | |
| Modes | Off, Mix (native plus audio-derived), Replace (audio-derived only, default); other mode names: Full audio, Bass mix, Pad speaker | [S37] C, [S38] C | The two naming schemes are not reconciled on the page |
| Source selection | per-process capture (include or exclude a process tree) available on Windows 10 build 20348 or later; the Fancy Haptics tool offers "feel only one app"; macOS tool taps a game or Wine PID | [S68] P, [S46] C, [S52] C | Still captures that process's whole mix, including dialogue and music |
| Stem routing (authored) | a music kick stem routed to a haptics aux bus; an SFX sent to an aux bus and EQ'd; Wwise RTPC switching between frequency assets | [S3] P, [S6] P | Needs access to buses we do not have |
| Per-asset panning | most assets panned slightly between left and right by emitter position; wind loop random-shifted between grips | [S5] P, [S18] S | |
| Priority and ducking | dedicated frequency range per category, strict playback limits, auto-duck by feedback priority | [S5] P | The only published priority scheme in an AAA game |
| Fatigue | tracks loud transient activity over time, adjusts dynamic range and tonal balance, and mutes some fatiguing elements | [S3] P (audio and haptics mix) | Principle only; no numbers |
| Speech accessibility | speech played as haptics on request (TLOU Part I) | [S16] S | Opt-in |
| Sound2Hap baseline algorithms | Perception-level mapping: two sinusoids at 175 and 210 Hz, 4096-sample frames; HapticGen: 200 Hz carrier modulated plus or minus 50 Hz by RMS energy with 10 ms windows; Pitch matching: 10 ms windows, 50% overlap. Mean ratings 31.2, 57.0, 62.6 respectively; frequency shifting 56.9 | [S34] P | Rated on a voice-coil actuator in a lab, not a game controller |
| Rumble-to-haptics (DSZ) | heavy motor mapped to 34 to 50 Hz on the left actuator; light motor to 85 to 110 Hz on the right; weak rumble lifted and smoothed; strength above 100% raises the ceiling up to double | [S41] C | |
| Rumble minimum pulse and staleness | a rumble level lasts at least 16 ms from the report that carries it; a level not taken within 100 ms is dropped | [S41] C | |
| Shaped rumble pulses | "Hurt" 50 ms full then 55% then 25%; "Explosion" 80 ms full then 60%, 35%, 15% at 150 ms per later step; "Broken block" a 35 ms tick; heavy 80 Hz tone, light 200 Hz tone with 4 ms ramps over USB (reference polyfill used 60 and 180 Hz) | [S54] C | Author states unverified on hardware at the time |

## 4. Classic rumble emulation

What the firmware and the tools do:

- **Firmware emulation exists.** The Linux driver comments say the original DualSense firmware simulated classic rumble using its haptics hardware, and the driver chooses it with a "compatible vibration" flag; a later firmware feature version (2.21) introduced a second method and a second flag, according to a kernel commit snippet (snippet only) [S63 read in part; commit message not opened]. The Linux driver scales the two force-feedback magnitudes (0 to 65535) down to two 8-bit motor values [S63].
- **SDL.** The PS5 driver stores each 16-bit rumble value shifted to 8 bits, then halves again in the report, which the code comment ties to matching Xbox strength; when either value is nonzero it sets the rumble-emulation bit and a bit that disables audio haptics; leaving the emulation bits off restores audio haptics [S62].
- **Observed lock.** A macOS developer found that sending legacy rumble with a "haptics select" bit as well locks the actuators in legacy emulation and the audio channels are ignored; the fix is to send only the compatible-vibration bit with motors zeroed [S52].
- **PS4 games on PS5.** Before April 2021 they used a soft buzz in place of the DualShock 4's two motors; a system update made it simulate the DualShock 4's feel with more texture; commenters were split, some too loud, some turned rumble off, some did not notice [S24, S25].
- **DSZ.** Its rumble-to-haptics conversion maps heavy to 34 to 50 Hz (left) and light to 85 to 110 Hz (right); "classic rumble always" uses the firmware emulation; report timing about 8 ms; minimum pulse 16 ms; stale drop 100 ms; "improved rumble" off gives a sharper legacy feel similar to DS4Windows' [S41]. DSX has a "rumble to haptics" option the reviewer describes as turning coarse PC rumble into tighter vibration and uses as default [S42].
- **Horizon-style project (hobby).** Shaped pulses instead of flat blocks because flat 300 to 500 ms blocks feel mushy; 80 Hz heavy and 200 Hz light tones over USB audio with 4 ms ramps; motors kept at zero in HID reports so haptics stay armed [S54].
- **How PS5 games mix legacy rumble and haptics:** not documented in any source. PS5-native games use haptics, and legacy rumble is the compatibility path for PS4 games [S24].
- **Competing frequencies for the two classic motors.** Proposals: 34 to 50 and 85 to 110 [S41]; 80 and 200 [S54]; 60 and 180 (reference polyfill in [S54]); 100 and 230 (an emulator pull request seen only as a search snippet, not opened). No source measured which pairs best match a real DualShock 4. This is open.

## 5. Latency facts

### 5.1 Pipeline stages

| Stage | Figure | Source (type) | Notes |
|---|---|---|---|
| WASAPI shared-mode default period | 10 ms; apps may request a smaller buffer via IAudioClient3 if the driver supports it (examples 5, 3, 1 ms); if one app requests a small buffer every app on that endpoint and mode switches to it | [S67] P (updated 2025-03-26) | |
| Windows 10 engine latency | render 1.3 ms; capture side about 0 ms; before Windows 10 about 6 to 12 ms | [S67] P | |
| Loopback | Shared mode only; copies the engine output into the capture buffer when the hardware has no loopback pin | [S66] P (updated 2025-04-16) | Whether IAudioClient3 small periods apply to loopback capture was not found. Unverified |
| Process loopback | Supported on Windows 10 build 20348 or later; if the target has no render stream you receive silence | [S68] P | |
| Loopback latency measurement | None found. A forum figure of about 22 ms for shared mode appeared only in a search snippet | snippet only | Not used |
| USB audio to the controller | No published figure | none | |
| BT haptic path | Estimate: about 10 to 11 ms PCM buffer, 20 to 40 ms BT HID path, 5 to 10 ms motor response, total 35 to 60 ms; up to 200 to 500 ms under load; "not measured on target hardware" | [S40] C | Explicitly unmeasured |
| BT packet period | 10.67 ms per report (64 samples at 3 kHz stereo) | [S40] C, [S41] C | |
| Real reports | Delay about 1 second or 300 ms growing over a session in DSX audio-to-haptics (USB) | [S48] C | Cause unknown |

### 5.2 What delay people notice

| Finding | Value | Source (type) | Caveat |
|---|---|---|---|
| Just noticeable haptic-audio asynchrony | about 24 ms, little response bias (2003) | Search snippet of an abstract (Adelstein et al., ICMI 2003), full text not opened | Snippet only |
| Window judged synchronous for noise and fingertip vibration | audio delay of about 50 ms to minus 25 ms, with the point of subjective simultaneity near an audio delay of 7 ms; a car-bump stimulus gave a wider window of 79 ms to minus 58 ms | Altinsoy 2003 and later, via secondary description in a search snippet (the PDF could not be decoded) | Snippet only. Stimulus-dependent |
| Reaction time | people react about 13 ms faster to sound than to touch | same | Snippet only |
| Vibrotactile asynchrony detection threshold | mean 63.5 ms for vibrotactile versus 7.6 ms for auditory; tested vibrotactile offsets 10 to 190 ms; earlier work cited 10 to 30 ms up to 179 ms | [S71] P (Lauzon, Russo, Harris 2020) | Detection of timing differences between two vibrotactile or two auditory stimuli, not audio-vs-tactile directly |
| Driving context threshold | haptic leads audio 123 ms, audio leads haptic 88 ms (means); range about minus 75 to 110 ms | [S74] P (Toyota Research Institute 2023, 13 analysed) | Steering-wheel force feedback and rumble strip, not hand-held; abstract and body disagree on an upper bound |
| Integration window | tactile lead of up to roughly 150 to 200 ms still facilitated detection; auditory lead window no more than about 50 ms (250 Hz tones) | [S70] P (Wilson, Reed, Braida 2009) | Detection task at threshold, not sync judgement |
| Virtual button guidelines | tactile 5 to 50 ms alone; in a tactile plus audio pairing, tactile 25 ms and audio 100 ms | [S75] P (Kaaresoja, Glasgow thesis 2016) | Touchscreen button feedback relative to the finger press |
| ADSR envelope asynchrony | 54, 265 and 57 ms for attack, decay and release | [S76] withdrawn (authors state results are wrong) | Do not cite |
| Direction | Sensitivity is greater when audio leads haptics | search snippet of an AES paper; [S74] gives the same direction (88 vs 123 ms) | Snippet plus [S74] |

Range of the evidence: 24 to about 120 ms depending on the task, with audio-leading the stricter side. Which side the game audio is on matters for us: our haptics are always late relative to the game's audio, so the stricter direction applies unless the user's audio device (Bluetooth headphones, for example) is itself delayed. That second case is OURS.

## 6. Implications for our pipeline

Context: the PC build gives us no haptic output and no separate buses. We capture the game's mix, filter it, and send it to the actuators, mixed with synthesised stand-ins for the game's two-motor rumble. Everything in this section is design for that situation.

### 6.1 Candidate rules

Evidence and judgement are kept apart. "Evidence" quotes what sources say; "OURS" is inference.

| # | Rule | Evidence | OURS | Rating |
|---|---|---|---|---|
| R1 | Do not send the full-band mix to the actuators. Band-limit it hard before anything else | Returnal's mirror-the-audio attempt failed [S2]; high frequencies make the controller audible [S6]; the dongle default is an 80 Hz cutoff [S37]; the passband preset is 20 to 500 Hz [S27] | The starting cutoff in 6.2 | strong (principle), weak (value) |
| R2 | Make the audio path respond to onsets and energy change, not to level alone | Immersion's segmenter compares a long-term average with a short-term value [S33]; TI's onset path [S31]; Meta's sensitivity parameter works from quick energy changes [S29]; 14 of 15 raters disliked converting continuous loud sound [S34]; Elden Ring menu music felt strong [S42] | Ratio of fast to slow follower, with a "sustain" control | moderate |
| R3 | Treat music and dialogue as the main false-positive classes and handle them by state first, filtering second | Dialogue as haptics is a deliberate accessibility feature elsewhere [S16], so it is wrong only by default; Shadows and Saros use stem and bus routing we lack [S3, S5] | Mute the audio path on pause, menu, loading and conversation states from game data; offer an opt-in speech mode | moderate |
| R4 | Reserve peak intensity for events; keep the baseline of audio-derived output below full scale and below the rumble path | Returnal's mid baseline [S1]; Saros fatigue system [S3]; Meta and Apple on restraint [S28, S30] | Cap the audio path at about 0.6 of full scale (6.2) | moderate |
| R5 | Rumble outranks audio-derived haptics: duck the audio path while synthesised rumble plays | Shadows auto-ducks by priority and limits playback [S5] | 6 to 9 dB duck, 5 ms attack, 150 ms release | moderate (principle), weak (values) |
| R6 | Never use the legacy rumble report while the audio stream is active. Synthesise rumble into the haptic stream | SDL disables audio haptics when rumble is nonzero [S62]; legacy flags lock the actuators [S52]; firmware hold of 150 ms [S41] | | strong |
| R7 | If legacy rumble must be used, send only the compatible-vibration flag and zero the motors afterwards to hand the actuators back | [S52], [S41] | Only as a fallback | moderate |
| R8 | Synthesise classic rumble as low-frequency carriers with short ramps and shaped decays, not flat blocks | Flat 300 to 500 ms blocks feel mushy; shaped steps proposed [S54]; minimum pulse 16 ms and stale drop 100 ms [S41]; minimum tone duration 25 to 30 ms [S72] | Carrier choice in 6.2 | moderate |
| R9 | Lift weak rumble and apply a compressive curve so small values stay perceptible, especially in 8-bit BT | DSZ lifts weak rumble and notes 8-bit rounding away faint effects [S41] | Curve exponent 0.7 | weak |
| R10 | Keep detectable latency low and bounded: no growing queue | DSX users report delay growing to 300 ms to 1 s [S48]; audio-leading asynchrony is the more noticeable direction [S74]; JND about 24 ms [snippet] | Drop-oldest queue limit 40 ms, resync to the capture clock | moderate (symptom documented, mechanism not) |
| R11 | Pan left and right using the stereo content of the capture, with a width control | Shadows pans by emitter position [S5]; Spider-Man 2 alternates grips [S18]; Returnal weights dash direction [S1] | Default width 0.5 between mono and full stereo | weak |
| R12 | Provide a hold or whitespace after events so consecutive hits stay distinct | Apple's four-taps-felt-as-three [S30]; Meta whitespace [S28]; Immersion minimum separation 50 ms [S33] | Hold 50 ms after a gate close | weak |
| R13 | Put a fatigue guard on sustained drive | Saros fatigue system [S3]; adaptation to sustained vibration over minutes [S73]; Meta/Apple on continuous effects [S28, S30] | Reduce gain 3 to 6 dB after sustained high drive | weak |
| R14 | Expose strength, cutoff or "detail", sensitivity and an Off switch for the audio path, plus a separate strength for rumble | Fancy Haptics modes and EQ presets [S46]; dongle intensity and cutoff [S37]; Sony system vibration intensity [S65]; Meta users adjust intensity [S28] | | moderate |
| R15 | Default to conservative values and let strength go above 100% only as an explicit option | DSX reviewers say it can overstimulate [S42]; DSZ and dongle allow up to 200% [S37, S41] | Default 70%, max 150% | weak |
| R16 | Use the 48 kHz USB path when available; treat BT as a degraded mode with its own tuning | BT is 3 kHz 8-bit and rougher than USB [S53, S40] | Detect transport and switch gains and cutoff | moderate |
| R17 | Capture only the game process, not the whole system | Process loopback exists [S68]; tools expose per-app capture [S46, S52] | Use include-process-tree mode on the game process | moderate |
| R18 | Gate the stream so it takes the actuators only when there is something to play | DSZ stream gating [S41]; TI 50 ms shut-off [S31] | Hold 50 ms, close 6 dB below open | moderate |
| R19 | Test by feel and by ear on the controller, and measure with the controller's own accelerometer | Shadows: hold the controller to the ear [S5]; the Horizon-style project measured motor inertia with the accelerometer [S54] | Use IMU reports for latency and response checks | moderate |
| R20 | Keep audio-derived content separate from the game's trigger effects and do not let both fire for the same event | Ghost of Yotei fixed haptic and trigger conflicts [S6] | Out of scope of this file except as a reminder | weak |

### 6.2 Recommended signal chain and starting parameters

All numbers are OURS unless a source is named. Treat them as the first values to try, and tune by feel and by the tests in 6.4.

```
game process audio
  -> [0] capture: process loopback, include game process tree, 48 kHz float, smallest stable period
  -> [1] state mute (pause, menu, loading, conversation) with 50 ms fade
  -> [2] stereo handling: width control (0 = mono to both, 1 = L/R preserved), default 0.5
  -> [3] high-pass 25 Hz, 2nd order
  -> [4] low-pass 150 Hz, 4th order (user range 80 to 250)
  -> [5] fast envelope: attack 1 ms, release 80 ms                    (dongle values)
         slow envelope: attack 150 ms, release 1.2 s
  -> [6] onset/energy-change gain: g_on = clamp((fast/slow - 1)/1.0, 0, 1)
         sustained floor: g = max(g_on, sustain)  with sustain default 0.3 (user 0 to 1)
  -> [7] gate: open at -34 dBFS post-filter AND at -20 dB re a 10 s rolling peak;
         close 6 dB below open; hold 50 ms                              (hold from TI patent)
  -> [8] strength: user 0 to 150%, default 70%; audio path ceiling 0.6 full scale
  -> [9] soft clip: x / (1 + |x|)                                       (dongle shaper)
  -> [10] fatigue guard: rolling 10 s RMS above 0.35 full scale reduces gain by 4 dB
         over 1 s; recover over 5 s
  -> [11] sum with synthesised rumble (rumble ducks audio path 6 to 9 dB, 5 ms attack, 150 ms release)
  -> [12] final peak limiter at 0.98 full scale
  -> [13] transport: USB 4-channel 48 kHz channels 3 and 4 (channels 1 and 2 silent);
          BT: 1-in-16 decimation to 3 kHz, 8-bit, report 0x32, per [S37, S40]
```

Rationale for each stage, with the evidence it leans on:

- **[0]** Process loopback is a documented feature [S68]; it removes other apps but not dialogue or music in the game's own mix. If process loopback is unavailable (older Windows), fall back to endpoint loopback; shared mode is required either way [S66].
- **[1]** Game-state muting is the only reliable way to stop dialogue in conversations. Dialogue during normal play will still reach [3] onward. This is a judgement, backed only by the finding that dialogue haptics is a distinct deliberate feature [S16].
- **[3] and [4]** Starting at 150 Hz keeps weapon and impact energy inside the 40 to 100 Hz range Reed calls the useful band [S6] and well under the 400 Hz ceiling of the dongle presets [S37]. Voice fundamentals sit in roughly 85 to 255 Hz (OURS, general knowledge, not from the sources), so any cutoff above about 100 Hz lets some speech through; this is why [6] and [7] are needed. The 25 Hz high-pass leans on the dev.to chain's DC concern [S52] and the 20 Hz Interhaptics floor [S27].
- **[5] and [6]** The fast follower uses the dongle's published 1 ms and 80 ms [S37]. The slow follower and ratio test are OURS, built from the long-term versus short-term idea in [S33] and the onset path in [S31]. The `sustain` floor keeps sustained rumble such as engines or rain at a reduced level instead of removing it, because rain, wind and sustained rumble are things authored titles do give haptics [S1, S5, S18].
- **[7]** The 50 ms hold is the TI example [S31]. The threshold values are OURS; the 0.1 to 0.2 normalised thresholds in [S32] suggest roughly minus 20 to minus 14 dB relative to peak, so the minus 20 dB relative gate is at the permissive end of that range.
- **[8]** The 70% default and 0.6 ceiling are OURS, following Returnal's "mid baseline" principle [S1] and leaving room for rumble. The dongle default is 100% [S37], so this is deliberately more conservative.
- **[9]** The soft-clip form is the dongle's [S37]; the macOS chain uses 0.92 times tanh [S52]. Either works; the choice is OURS.
- **[10]** Principle from Saros [S3]; numbers OURS and weak.
- **[11]** Ducking follows Shadows' priority ducking [S5]; values OURS.
- **[13] BT** The decimation by 16 is safe only because [4] already removes content above 150 Hz, well under the 1.5 kHz Nyquist of a 3 kHz stream (OURS reasoning). The source dongle uses a fixed 1-in-16 decimation without a resampler [S37].

### 6.3 Synthesised rumble starting values

OURS, drawn from the proposals in section 4.

| Item | Starting value | Basis |
|---|---|---|
| Heavy (left) carrier | 45 Hz, allowed 34 to 60 | DSZ band 34 to 50 [S41]; Reed's useful band starts at 40 [S6] |
| Light (right) carrier | 100 Hz, allowed 85 to 120 | DSZ 85 to 110 [S41]; others used 80 to 230 [S54] |
| Attack ramp | 4 to 5 ms | 4 ms ramps in [S54] |
| Minimum pulse | 16 ms | [S41] |
| Short pulse shaping | full, then about 55%, then about 25% over about 50 ms for hit-like events; four steps decaying to 15% over roughly 0.5 s for explosions | [S54] |
| Drop stale input | input older than 100 ms is discarded | [S41] |
| Compressive curve | output = input to the power 0.7 | OURS, from the "lift weak rumble" idea [S41] |
| Carrier choice | The two motors may be A/B tested between the 34/85, 45/100 and 80/200 pairs | No measurement favours one |

### 6.4 What to verify before trusting any of this

1. Measure end-to-end latency (capture to felt onset) with the controller's accelerometer in the input reports. The Horizon-style project used it to measure motor settling [S54]; it is OURS that the same method gives onset latency. Compare USB with BT.
2. Sweep a tone across channels 3 and 4 while recording the accelerometer, to get a response curve and find the strongest band. Nobody has published one.
3. Play the Outer Worlds 2 mix through the chain with dialogue-heavy, music-heavy and combat segments and log false-open rate of the gate.
4. Check whether IAudioClient3 small periods work with loopback capture (unverified, section 7).
5. Check that the rumble path and audio path hand over correctly with the firmware hold of 150 ms [S41] and the lock behaviour [S52] on the current firmware.

### 6.5 Noise, fatigue and battery (inputs to the options screen)

- **Noise:** the actuators can be heard; Reed attributes this to higher frequencies [S6]; the controller can also whine when worn (snippet only, [S82]).
- **Fatigue:** Saros's team found relentless combat fatiguing and built a system to limit it [S3]. Adaptation to sustained vibration is peripheral and takes minutes [S73].
- **Battery:** a Game Informer test relayed by Notebookcheck on 2026-11-29 put a heavily haptic and trigger-heavy game at about 4 h 30 min on a standard controller and 3 h 40 min on the Edge, against nearly twice as long in other games; the test method was not described and the cost of haptics alone was not separated [S77]. Earlier press about Astro's Playroom battery drain was not opened this pass.
- **Options that good implementations expose:** Sony's system settings expose vibration intensity, trigger effect intensity, speaker volume and indicator brightness [S65]; Deathloop offers vibration and trigger effects as separate off options [S20]; Fancy Haptics exposes modes, per-app source, presets and EQ [S46]; the dongle exposes intensity, cutoff and mode [S37].

## 7. Conflicts and unverified items

### 7.1 Conflicts between sources

- **Classic-rumble carrier frequencies:** 34 to 50 and 85 to 110 [S41]; 80 and 200 [S54]; 60 and 180 reference [S54]; 100 and 230 (snippet only). No measurement decides it.
- **Actuator "useful" range:** 40 to 100 Hz golden range [S6], 20 to 500 Hz preset [S27], 80 to 400 Hz filter presets [S37], claimed 55 to 90 Hz resonance [S52], "10 Hz to 20 kHz" response [S6]. These describe different things (response, preset, resonance) and none is measured.
- **Envelope timing:** attack 1 ms and release 80 ms [S37]; instantaneous attack with 2 ms release in a patent [S31]; 0.25 and 10.4 ms by a commenter's conversion [S52].
- **Asynchrony thresholds:** about 24 ms [snippet], 63.5 ms [S71], 88 to 123 ms [S74]. Different tasks and devices.
- **Direction of asynchrony tolerance:** audio-leading is more detectable in [S74] and in snippets, but the 2009 detection study found facilitation for tactile leads only up to about 200 ms and no integration when audio leads beyond about 50 ms [S70]; that experiment is a threshold-detection design.
- **DualSense BT haptics on PC:** a 2026 article says Windows' Bluetooth stack cannot carry the haptic stream and DSX works around it [S45]; community tools send the 0x32 HID report directly [S39, S40]. These are compatible; the first is about the audio route, the second about HID.
- **Steam Input haptics (2020):** one outlet reports rumble, "some haptics" in progress [S64]; another outlet (search snippet) says haptics not yet included. Not resolved.
- **Mode names in the dongle docs:** "Replace / Mix / Off" versus "Full audio / Bass mix / Pad speaker" are not reconciled [S37].
- **Search-summary error caught:** a search summary credited a Rift Apart audio lead with haptics quotes; the opened page has no such quotes [S14].
- **Withdrawn paper:** Balandra and Hasegawa's envelope asynchrony thresholds were withdrawn by the authors for being wrong [S76]. Not used.

### 7.2 Not verified or not retrievable

- Actuator hardware: Actronika's two teardown articles (403), the IMEKO accelerometer study (login page), iFixit and EE World teardowns (404 and 403). No measured frequency response, resonance or acceleration.
- Sony: developer documentation, the Sony Technology 2020 report itself, and any tool named "Vibration Designer" outside Shadows' account. The press pieces describe the tool but not parameters [S23]. Whether the neural-network claim is accurate is unverified.
- GDC: the Astro Bot "Feel the World" session abstract was read [S12]; slides and recording were not found. Insomniac's GameSoundCon 2025 haptics session listing was read [S7]; content not found.
- Audiokinetic: Wwise Motion pages and Q&A threads returned 403. The claims in search snippets (Motion Bus device named for DualSense haptics, driver assignment DualSense-2Channel, weak rumble compared to Xbox, a Windows channel leak into Game Bar audio) are snippet only and unconfirmed. Wwise Motion's DualSense support in current versions was not confirmed from documentation.
- Unreal Engine: Epic documentation pages returned only a heading; a forum search snippet says Epic's haptic effect asset did not drive the DualSense in an issue report [S83 snippet only]. The third-party plugin thread was read [S60].
- Apple: Core Haptics and HIG pages are script-rendered and returned only a title; Apple evidence rests on the WWDC19 session transcript [S30] only.
- Lofelt and Meta Haptics Studio: Lofelt's own guidance was not found; Meta's pages were read [S28, S29].
- Perception: Altinsoy 2003 (PDF not decodable), Adelstein 2003, Merchel and Altinsoy 2014, Verrillo and Gescheider threshold curves and adaptation magnitudes, all via snippets only. Temporal resolution (gap detection) for touch not found.
- Latency: no measured WASAPI loopback figure, no measured USB or BT haptic output latency anywhere. The only BT number is SAxense's unmeasured estimate [S40]. The Gamepadla input-latency page returned 403 and measures input, not haptics.
- Whether IAudioClient3 small periods apply to loopback capture.
- Whether process loopback delivers the game's mix in the endpoint's mix format (channel count, speaker layout) for surround setups.
- Game coverage: Cyberpunk 2077, Alan Wake 2, Death Stranding Director's Cut, Spider-Man Miles Morales, Ghost of Tsushima Director's Cut and Horizon Forbidden West design details have no read primary source. The Horizon claims are reviewer impressions only (snippet).
- PS4 compatibility: the Kurt Margenau claim that Naughty Dog said the firmware update made haptics better was in a search snippet; the GamesRadar page was truncated and another outlet's page did not mention him.
- DS4Windows rumble mapping and DSX presets: no documentation retrieved. DSX's Steam page names no modes or values.
- Player complaint corpus: only a handful of forum threads were opened. No systematic survey exists in what we found, so "what players report" is a sample, not a measurement.
- A Sound Effect interviews carry no date in the fetched text. Saros is a 2026 release by our inference from the text, not a stated date.
- Several design claims are single source: Digital Trends on waveform data, the 40 to 100 Hz band, the 10 Hz to 20 kHz response, DSZ's 150 ms hold, the 8-bit amplitude range, the 55 to 90 Hz resonance.

## 8. Source list

Types: P primary, S secondary, C community. Dates are as shown on the page or n/d if none. "Used for" is one line.

### 8.1 Pages opened and read

1. https://blog.playstation.com/2021/05/13/how-housemarque-created-returnals-immersive-dualsense-controller-effects/ (P, 2021-05-13). Returnal pillars, rain, mid-baseline budgeting, sound-design approach to haptics.
2. https://asoundeffect.com/returnal-game-audio/ (P, n/d). Returnal audio team: haptics-as-speaker-set failed, procedural synth and granular rain, sound-derived haptics.
3. https://www.asoundeffect.com/saros-game-audio/ (P, n/d). Saros haptics authored per designer, aux-bus kick stem, RTPC low-ammo cue, fatigue system.
4. https://www.asoundeffect.com/god-of-war-ragnarok-game-audio/ (P, n/d). Ragnarok haptics scope, handedness, footsteps of a small creature, tracker field.
5. https://www.asoundeffect.com/assassins-creed-shadows-game-audio/ (P, n/d). Vibration Designer, Tone Generator, panning, overlap risk, priority ducking and limits.
6. https://www.asoundeffect.com/ghost-of-yotei-game-audio/ (P, n/d). Four authoring approaches, 40 to 100 Hz range, 10 Hz to 20 kHz claim, audible high-frequency resonance.
7. https://info.audiokinetic.com/gamesoundcon-2025 (P, session 2025-10-28). Insomniac haptics, Wwise workflow and mixing session listing.
8. https://blog.playstation.com/2024/09/09/astro-bot-how-team-asobi-created-a-unified-vision-for-fun/ (P, 2024-09-09). Process notes only; no haptics detail.
9. https://blog.playstation.com/?p=343436 (P, 2020-11-11). Astro's Playroom: surfaces felt while rolling; two years of experiment.
10. https://gamedeveloper.com/game-platforms/-i-astro-s-playroom-i-devs-played-a-key-part-in-the-creation-of-the-ps5-s-dualsense (S, 2020-10-06). Weekly meetings with hardware team for nearly two years.
11. https://www.digitaltrends.com/gaming/playstation-5-dualsense-changes-development/ (S, 2020-12-01). Waveform-derived haptics, audio designers earlier, content chosen by feel, restraint remark.
12. https://gdcvault.com/play/1035347/Feel-the-World-The-DualSense (P, GDC 2025). Abstract of the Astro Bot DualSense talk.
13. https://news.mynavi.jp/article/20240913-3023111/ (S, 2024-09-13). Astro Bot surface and event haptics, reviewer descriptions.
14. https://www.playstation.com/en-fi/editorial/how-ps5-helped-make-ratchet-and-clank-rift-apart-possible/ (P, 2021). Rift Apart haptic categories and range.
15. https://www.playstation.com/en-vn/editorial/how-gran-turismo-7-harnesses-the-power-of-ps5/ (P, 2022). Kerb, tyre-slip haptics.
16. https://www.engadget.com/the-last-of-us-part-i-accessibility-options-ps5-dualsense-haptic-feedback-dialogue-184250734.html (S, 2022-08-26). Dialogue haptics as accessibility, prototype origin.
17. https://wccftech.com/final-fantasy-xvi-will-use-the-dualsense-to-portray-details-that-were-never-possible-before/ (S, 2023-03-31). Cutscene sound effects converted to haptic data.
18. https://mobilesyrup.com/2023/10/19/insomniac-games-marvels-spiderman-2-ps5-tech-interview (S, 2023-10-19). Spider-Man 2 audio-first haptics, wind loop L/R shifting.
19. https://blog.playstation.com/2021/10/25/the-tactile-experience-of-playing-call-of-duty-vanguard-on-ps5/ (P, 2021-10-25). Vanguard haptic categories.
20. https://www.playstation.com/en-us/editorial/how-deathloop-harnesses-the-power-of-ps5/ (P, 2021). Deathloop haptics, options for disabling.
21. https://wccftech.com/dualsense-haptics-is-tuned-individually-for-every-weapon-in-black-ops-cold-war/ (S, 2020-11-10). Per-weapon tuning claim.
22. https://gamingbolt.com/demons-souls-combat-feels-grittier-darker-and-deadlier-thanks-to-ps5-dualsenses-haptics-says-developer (S, 2020-08-20). Demon's Souls haptic intent.
23. https://www.pushsquare.com/news/2020/08/ps5_can_generate_haptic_feedback_from_sound_effects (S, 2020-08-31). Sony report on waveform tool and near-automatic sound-to-vibration.
24. https://www.pushsquare.com/news/2021/04/ps5_controllers_haptic_feedback_improved_in_ps4_games (S, 2021-04-16). PS4 games get simulated DualShock 4 rumble; player comments.
25. https://www.kitguru.net/gaming/mustafa-mahmoud/dualsense-update-greatly-improves-haptics-on-ps4-games (S, 2021-04-19). Same update.
26. https://www.razer.com/newsroom/product-news/razer-unleashed-a-new-age-of-haptics-by-offering-interhaptics-design-tool-and-sdk-to-game-studios-developers-for-free (P, 2022-11-29). Interhaptics audio-to-haptics, DualSense support.
27. https://doc.wyvrn.com/docs/interhaptics-sdk/haptic-composer/audio-to-haptics-settings/ (P, n/d). Audio-to-haptics settings; DualSense passband 20 to 500 Hz.
28. https://developers.meta.com/horizon/design/haptics-best-practices/ (P, n/d). Haptics best practices: whitespace, restraint, sync, user intensity.
29. https://developers.meta.com/horizon/documentation/unreal/unreal-haptics-studio-feature-walkthrough/ (P, n/d). Audio-analysis parameters of Haptics Studio.
30. https://developer.apple.com/videos/play/wwdc2019/810 (P, 2019). Core Haptics: transient versus continuous, sync, restraint.
31. https://patents.google.com/patent/US11361633B2/en (P, granted 2022-06-14). Onset detection, 175 Hz carrier, 50 ms shut-off, envelope follower.
32. https://patents.google.com/patent/EP3667465A1/en (P, published 2020-06-17, withdrawn). Envelope-based conversion, thresholds, carriers.
33. https://patents.google.com/patent/US8000825B2/en (P, 2011-08-16). Sub-band event detection, separation and duration values.
34. https://arxiv.org/html/2601.12245 (P, 2026-01, CHI 2026). Sound2Hap, four baselines and their parameters, rater preferences.
35. https://nintendosoup.com/hd-rumble-tools-allow-developers-to-easily-create-rumble-from-sound-effects/amp (S, about 2018). HD Rumble from sound effects.
36. https://gonintendo.com/stories/327995-switch-dev-shares-an-interesting-detail-on-hd-rumble-and-sound-ef (S, 2019-02-04). Same.
37. https://github.com/loteran/DS5Dongle (C, n/d). Filter, envelope, shaper, decimation, modes, latency fix.
38. https://loteran.github.io/ds5dongle-config/ (C, n/d). Auto-haptics settings and ranges.
39. https://github.com/egormanga/SAxense (C, 2025). BT haptic stream proof of concept.
40. https://drqp.readthedocs.io/en/latest/Dev/saxense-feasibility.html (C, 2025 or later). Report format, rates, unmeasured latency estimate.
41. https://github.com/MaximumFreak/dsz/wiki (C, n/d). Rumble-to-haptics bands, timing constants, stream gating, levels.
42. https://www.kitguru.net/desktop-pc/mustafa-mahmoud/kitguru-games-dsx-unlocking-the-full-power-of-dualsense-on-pc/ (C/S review, n/d). DSX audio-to-haptics, rumble-to-haptics, Elden Ring observations.
43. https://store.steampowered.com/app/1812620/DSX/ (C, n/d). DSX features at a high level.
44. https://store.steampowered.com/app/2345650 (C, add-on released 2023-10-27). DSX+ DLC status, review score.
45. https://www.notebookcheck.net/DualSense-PS5-controller-gains-haptics-over-Bluetooth-on-PC-closing-gap-with-Xbox.1321356.0.html (S, 2026-06-13, updated 2026-10-05). DSX Bluetooth haptics workaround.
46. https://store.steampowered.com/app/5086120/ (C, n/d). Fancy Haptics modes, per-app capture, presets, reviews.
47. https://www.notebookcheck.net/Feel-the-sound-Steam-Controller-mod-turns-game-audio-into-haptic-feedback.1396268.0.html (S, 2026-09-10). LiveHaptics gain, bass, limiter chain.
48. https://steamcommunity.com/app/1812620/discussions/0/4291440749282666660/ (C, 2024-03 to 2024-07). DSX audio-haptic delay reports.
49. https://steamcommunity.com/app/1812620/discussions/0/603020764386481016/ (C, 2025-01 to 2025-06). DSX Haptic Feedback Mode vs audio mode.
50. https://steamcommunity.com/app/1259420/discussions/0/839501827476167262/ (C, n/d). Days Gone with DSX: settings used and a hard-coded audio device name.
51. https://steamcommunity.com/app/1850570/discussions/0/3265680184982387148 (C, 2022-03-30). Death Stranding DC on PC: audio device and Steam Input.
52. https://dev.to/samuelsluiter-cyber/live-ps5-dualsense-audio-to-haptics-on-macos-without-blackhole-swift-6-coreaudio-process-tap-12eh (C, Dec 10, year not shown). Filter chain and the legacy-rumble flag lock.
53. https://github.com/Jellybit/DualSense-Haptic-Designer (C, n/d). USB channel layout, BT format and caveats.
54. https://github.com/ludovic111/horizon/pull/361 (C, n/d). Shaped rumble pulses, 80/200 Hz tones, measured motor settling.
55. https://github.com/WujekFoliarz/DualSenseY-v2 (C, n/d). Feature list.
56. https://github.com/WujekFoliarz/DualSenseY-v2/issues (C, 2025 to 2026). Issue list incl. low-pass request.
57. https://newreleases.io/project/github/WujekFoliarz/DualSenseY-v2/release/25 (C, n/d). Audio-to-haptics bug fix notes.
58. https://wccftech.com/dualsense-controller-shown-playing-dooms-original-soundtrack/ (S, 2020-11-10). Early demo of audio through the actuators.
59. https://www.godotengine.org/asset-library/asset/3202 (C, n/d). Muted-bus approach.
60. https://forums.unrealengine.com/t/enhancing-immersion-with-haptic-feedback-and-audio-based-vibration-support/2569635 (C, 2025-06-21). Third-party UE plugin audio-based vibration.
61. https://freedom251.com/how-audio-to-haptics-works-in-game-controllers/ (C, 2026-10-26). Generic explainer; low quality, no numbers; used only for the general pipeline description.
62. https://skia.googlesource.com/third_party/sdl/+/master/src/joystick/hidapi/SDL_hidapi_ps5.c (P, mirror, n/d). Rumble mapping and the disable-audio-haptics bit.
63. https://cos.googlesource.com/third_party/kernel/+/00c059b5e633ba65a380fed13ae9d1d3503be953/drivers/hid/hid-playstation.c (P, partial read). Rumble scaling, emulation flags.
64. https://www.laptopmag.com/news/ps5-dualsense-gets-more-advanced-support-on-steam-heres-what-works (S, 2020-11). Steam Input DualSense support state.
65. https://www.playstation.com/en-sk/support/hardware/adjust-general-controller-settings/ (P, n/d). PS5 vibration, trigger, speaker, brightness settings.
66. https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording (P, updated 2025-04-16). Loopback shared mode only.
67. https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/low-latency-audio (P, updated 2025-03-26). Engine and buffer latencies, IAudioClient3.
68. https://learn.microsoft.com/en-us/samples/microsoft/windows-classic-samples/applicationloopbackaudio-sample/ (P, updated 2026-02-20). Process loopback, silence if no streams.
69. https://kanuan.github.io/DS4WSite/troubleshooting/input-delay-bt (C, n/d). DualSense input delay and output-mode notes.
70. https://pmc.ncbi.nlm.nih.gov/articles/PMC2771057 (P, 2009). Wilson, Reed, Braida: auditory-vibrotactile integration and onset asynchrony.
71. https://pmc.ncbi.nlm.nih.gov/articles/PMC7181424 (P, 2020). Lauzon, Russo, Harris: vibrotactile asynchrony thresholds.
72. https://pmc.ncbi.nlm.nih.gov/articles/PMC11814341/ (P, 2025-02-11). Pulse-to-vibration duration threshold 25 to 30 ms.
73. https://pmc.ncbi.nlm.nih.gov/articles/PMC4752302 (P, 2015). Klöcker et al.: vibrotactile adaptation is peripheral.
74. https://arxiv.org/html/2307.05451v1 (P, 2023). Audio-haptic asynchrony thresholds in a driving context.
75. https://theses.gla.ac.uk/7075 (P, 2016). Latency guidelines for touchscreen feedback.
76. https://arxiv.org/abs/1906.11571 (P, 2019, withdrawn). Envelope asynchrony thresholds; authors say results are wrong.
77. https://www.notebookcheck.net/GTA-6-is-draining-PS5-DualSense-controller-batteries-almost-twice-as-fast-as-other-games-testing-reveals.1462924.0.html (S, 2026-11-29). Battery runtime in a haptic-heavy game.
78. https://learn.microsoft.com/en-us/windows-hardware/design/component-guidelines/input-haptics-implementation-guide (P, 2026-05-27). Read; about touchpads and mice, not used as evidence.
79. https://www.famitsu.com/article/202502/33186 (S, 2025). Read; contained no haptic design detail.

### 8.2 Seen only as search snippets, or failed to load (not used as evidence unless labelled)

- S80: Tom's Guide Horizon Forbidden West article (fetch returned navigation only) and a GamesRadar piece; reviewer claims through search summary only.
- S81: Kotaku and MP1st Cyberpunk 2077 DualSense coverage (snippet only).
- S82: iFixit answers and PS5 community threads on controller noise (snippet only).
- S83: Unreal issue UE-199872 and forum answers on the haptic effect asset (snippet only).
- S84: Audiokinetic Q&A 9132, 12491, 12930, 14453 and blog "Keeping it Steady with Motion Source" (403 on every fetch; snippet only).
- S85: Actronika teardown and review articles (403); IMEKO accelerometer paper (login page); iFixit and EE World teardowns (403/404).
- S86: Altinsoy 2003 PDF (saved but not decodable by our tools), Adelstein 2003 abstract, Merchel and Altinsoy 2014 JAES abstract, Verrillo and Gescheider Springer PDFs (redirect to login).
- S87: GamesRadar Sony tool article and TLOU2 compatibility article (truncated to headline); TweakTown (403); TechRadar "Sony will help developers" (headline only); Digital Trends QA mirror (DNS failure).
- S88: Apple developer documentation pages for Core Haptics and HIG (script rendered; the fetch returned a title only, and its answer used general knowledge, which we discarded).
- S89: PC Gamer article on DualSense haptic support (headline only), Windows Central Metro Exodus (headline only), Gamepadla comparison (403), PipeWire issue 2486 (bot wall), PCGamingWiki talk page (403), Cheat Code Central articles (403), web.archive.org (blocked by the fetch tool), Wine mailing list message (403), Steam Controller TechSpot article (403), emulator PR ivall/xcl 710 (HTTP 451; snippet only).
- S91: Meta Haptics Studio Unity sample page and Meta best-practice pairing advice as summarised in a search result (page not opened).
- S90: Kernel commit about the firmware 2.21 vibration method (404 on the mirror; the claim appears only in a search snippet).

Counts: 79 pages opened and read in section 8.1, of which 3 yielded little or nothing usable ([S78], [S79], [S8] for haptics). Section 8.2 groups about 40 further pages that failed or were snippet-only.
