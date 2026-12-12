<!-- T28 research, run wf_0023fe4a-697, depth exhaustive, 2026-12-11. Sections 1-9 and Caveats/Open questions/Sources are the Workflow's report verbatim; the three "Our additions" sections at the end are the session's own, built from the verified digest (docs/research/lightbar-digest.json). -->

> **Run stats:** 50 sources fetched, 104 claims extracted, 80 verified by three-vote check: **24 confirmed, 56 refuted**. Overall confidence: **medium**. 301 agent calls, 2 Opus. Many "refuted" claims failed for lack of support, not because they were disproven. The earlier pass is `lightbar-speaker-options.md`; this file does not replace it.

# DualSense and DualShock 4 light bar, player-indicator and mute LED practice: second-pass findings for an Outer Worlds 2 PC mod

## Executive summary

This second research pass set out to go beyond `docs/research/lightbar-speaker-options.md`. After three-vote adversarial checking, 24 claims from 50 sources survived, and most of them deepen DualShock 4-era evidence rather than adding modern titles.

The most useful new material is developer and Sony intent:
- Supergiant tied Transistor's light bar to the exact hue of an in-game object and synced its flashing to a voice [37].
- Sony said the bar was built for VR tracking and has to stay lit as a power indicator [40].

The PC-side findings are narrow but practical:
- Microsoft's GameInput 3.5 DualSense helper uses USB-format reports and makes no Bluetooth or system-wide claim [22].
- DSX advertises lighting control but documents no conventions [26].

The PS5 brightness setting has three levels at a known menu path [6][43]. No claim survived for any of the specifically requested modern titles, for player-indicator or mute LED conventions, for photosensitivity limits, or for colour-reproduction data. Those gaps are listed explicitly at the end.

## 1. Why the light bar exists, and what Sony said about it

### VR tracking, not game signalling, drove the hardware
- Sony designer Jed Ashforth, quoted via TechRadar in Game Developer, said of the light bar: "It was for tracking for VR" [40].
- He also said his department (the Project Morpheus team) insisted on including it [40].
- Several outlets carried the same quote in May 2014. The original TechRadar text could not be fetched, so the exact primary wording is unverified [40].

**Design implication (inference):** gameplay signalling was a secondary use from the start. That fits the bar's placement, which faces away from the player.

### The bar is always on by design
- Shuhei Yoshida said: "We need to keep it on, even if it's dark, because that's the only way to tell the controller is switched on." The article calls this "kind of required" [40].
- This is one secondary source, with no primary transcript found. The prior research file records Yoshida also saying developers can change the light in-game, which is consistent with this [40].

### Brightness could be reduced but not switched off on PS4
- A PS4 firmware update in April 2014 (the month before the May 8, 2014 article) "would allow" users to dim the DS4 light bar [40].
- The same article says "there's no way to disable the light bar" [40].
- The firmware number (1.70) and the Bright/Medium/Dim names come from the prior file's sources, not from this pass.

### Hardware form went through iterations
- An early DS4 prototype placed the light bar further out so it could be seen from above [38].
- A more rectangular version was judged too bulky, and the shape changed [38].
- This is a 2013 secondary report about hardware form. It bears only indirectly on in-game colour use.

### A claim about subtlety did not survive
A claim that Sony's Toshimasa Aoki said the bar was deliberately subtle and peripheral, because many players game in the dark, was **refuted** in verification. Do not treat "Sony designed it to be subtle" as established [38][39].

## 2. Resting (baseline) colour: identity and object matching

### Transistor: match the colour of the thing that talks to you
- Greg Kasavin, Creative Director of Supergiant Games, wrote on the PlayStation Blog (October 3, 2013) that the team matched the DS4 light bar to "the exact turquoise hue of the in-game weapon" [37].
- "Exact" is the developer's own description, not a measurement. No RGB value was published [37].
- The post is a developer statement on Sony's official blog, which makes it one of the few primary sources in this set [37].

### Infamous Second Son: karma strength and contextual colour
- An Engadget/Joystiq roundup says Second Son used the *strength* of the light bar's hue to show the player's karma level, with strong red reading as evil [41].
- It also matched the light bar to the colour of graffiti the player was spray-painting [41].
- **Confidence: low to medium.** It is a single secondary source. The article quotes neither Sucker Punch nor Sony, and the descriptions are the author's own [41]. It gives no thresholds, colours or rates.
- This is the only verified example in the set where *saturation or intensity*, rather than hue, carries a value. That is a technique worth noting for a mod.

### GTA V: per-character colour (lead only)
One verifier found a PlayStation Blog post (November 13, 2014) saying the bar "will change colour based on the character you are playing". That post is not in the numbered source list and was not independently verified here, so treat per-character colour in GTA V as a lead, not a finding [11].

A competing GamingBolt description (red when wanted, blue otherwise) was **refuted** [11].

## 3. State and event signalling

### Health: Killzone Shadow Fall (corroborated again, still secondary)
- Killzone Shadow Fall used the light bar colour to represent player health [42].
- At the PlayStation Meeting demo, game director Steven ter Heide faced the audience while the bar changed as he was hit [42].
- In the demo, the colour went from green toward red as hit points dropped [42].
- Provenance: Shuhei Yoshida's comments to EDGE, relayed by Push Square. The EDGE interview itself was not opened [42].
- Reviews of the shipped game, noted by verifiers, disagree on the exact path (green to red; green to orange to red; blue to yellow to red), and one limits the effect to single-player. Treat "green to red" as the demo behaviour, not a confirmed retail palette [42].

### Voice and speaker sync: Transistor
- The light bar flashed in sync with the weapon's voiceover, so the bar pulsed while the sword spoke [37].
- Supergiant described the sync as "in perfect sync" [37]. That is a pre-release self-report with no timing values.
- **Relevance to OW2 (inference):** this is the closest precedent for dialogue-speaker cues, for example pulsing a companion's or a ship AI's colour while it speaks.

### Wanted level and police: GTA V
- Push Square (5 Nov 2014) reported that GTA V on PS4 flashes the light bar "blue and red when you're in a police chase" [8].
- GamingBolt attributes the discovery of the DS4 features to Gizmodo, so its account is secondhand and pre-release [11].
- No flash rate is given [8].
- A competing Engadget claim, that GTA 5 flashed red and blue during pursuit, was itself **refuted** in verification. So the strongest verified statement is "pre-release reporting said so", not "the shipped game did so" [8][11].

### Ability charge (adjacent, not light bar)
- Life is Strange: True Colors ramps left-trigger resistance as Alex's power builds [2].
- This is a trigger effect, not a light bar effect. It is included because it shows a "charge builds, feedback intensifies" pattern that could be mirrored in light bar intensity.
- The game's emotion-colour aura claims (red, purple, blue and gold for Anger, Fear, Sadness and Joy) were **refuted** in this pass. The prior file's entry rests on its own sources.

### Refuted or unconfirmed in this pass
Do not cite these as fact from this pass:
- Destiny (2014): red for low health, yellow for super charged.
- Alien Isolation: white pulse against green.
- Resident Evil Village: green, yellow/orange and red health colours. This remains **unverified**; BGR's account was refuted.
- The Last of Us Part I on PC: purple glow, and health shown in green and red.
- Jedi and Hogwarts Legacy repeats sourced to BGR.
- God Eater 3 on PC: a white menu glare report.

## 4. Animation craft, priority and photosensitivity

No verified claim in this pass gives:
- fade or cut timings;
- pulse shapes or rates;
- rules for layering several states;
- flash durations;
- WCAG, Xbox Accessibility Guideline or Game Accessibility Guidelines limits applied to controller LEDs.

The prior file's three-flash limit (WCAG 2.3.1 and related guidelines) remains the only guidance on hand.

A claim that Sony's PS5 accessibility support page has no light, flashing or photosensitivity setting was **refuted**. Whether Sony offers any controller-light accessibility setting beyond brightness is therefore unresolved [44].

The only verified hints on craft are qualitative:
- "in perfect sync" with voice [37];
- hue strength scaling with a value [41];
- a two-colour police flash [8].

## 5. Colour choice, reproduction and visibility

Nothing verified covers:
- colour-blind-safe status palettes for the light bar;
- per-hue perceived brightness;
- colour accuracy;
- the touchpad diffuser;
- room-lighting visibility;
- battery cost.

The one related signal is a forum report that a white light bar was uncomfortably bright in a dim room compared with red. That claim was **refuted**, so it cannot be relied on [13].

Linux driver material (`dualsensectl`, `hid-playstation`) was gathered, but its specific claims (RGB 0-255 plus brightness, LED brightness levels 0-2, mute LED on/off/pulse) were **refuted** or rated unreliable [18][19][20][29][30]. Treat them as unverified until checked against kernel source.

## 6. Player-indicator LEDs and mute LED

No claim survived about:
- player-indicator LED conventions (for example, one to four lit for Players 1 to 4);
- creative uses such as ammo pips;
- the mute LED's pulse mode;
- whether players notice these LEDs.

The PlayStation Blog's 2021 developer roundup was checked. A claim that it names no player-indicator or mute LED use was itself refuted, so even the negative cannot be stated with confidence [36].

GameInput 3.5's exposure of player LEDs and the mute LED on PC was also **refuted** as stated [22][23]. This whole topic remains open.

## 7. PC specifics

### Microsoft GameInput 3.5 DualSense helper
- Per Beebom (September 10, 2026), GameInput 3.5 "does not add system-wide native support" for the DualSense [22].
- Its implementation is built around USB-format reports, and Microsoft has not indicated Bluetooth support [22].
- A verifier read Microsoft's own GitHub README (microsoftconnect/GameInput, companion/DualSense). It says the helper "does not implement Bluetooth framing" and "makes no claim of Bluetooth support". It describes a USB-format output report with ID 0x02 and says it "is not an official Sony SDK" [22]. That primary detail came via the verifier and is not in the numbered list.
- Report size is inconsistent: secondary coverage says 64 bytes, while the README read says 63 bytes. A claim stating 64 bytes was refuted [23].
- The allthings.how explainer gives no light bar colours, pulse or fade rates, or lightbar-specific API calls, so it cannot verify any per-state values [23].

**Implication for the mod (inference):** do not assume a Windows system path will drive the light bar over Bluetooth. A mod that writes HID output reports itself has to handle Bluetooth framing and CRC on its own.

### DSX
- DSX's Steam page lists Paliverse as developer and publisher, released June 24, 2022 [26].
- It lists support for the DualSense, DualSense Edge and DualShock 4 (USB, Bluetooth and adapter). This is the vendor's own claim and was not independently tested [26].
- It advertises "Personalize LEDs, colors, and lighting scenes" but gives no hues, rates or per-game mappings. It is not evidence for any light bar convention [26].

### Unreal Engine
- On the Unreal Engine forums (July 2020), a community reply said PS4 support is under NDA. It guessed ("i think") that licensed developers would find light bar APIs in UE4's PS4 support [12].
- This is speculation, not Epic documentation [12].
- A related claim, that this was the thread's only reply, was refuted.

### Native PC light bar support in games and mods
No verified claim identifies:
- which PC games drive the light bar natively;
- Steam Input's light bar features;
- any community mod's mappings or values.

## 8. Player options and accessibility reviewers

- The PS5 setting lives at Settings, then Accessories, then Controller (General), then "Brightness of Controller Indicators" [6].
- Per the verifier, PlayStation's support page gives the same path and says the setting also applies to the DualShock 4. The DualSense Edge has its own entry [6].
- The setting offers three levels. Digital Trends does not name them [43]. Other sources name them Bright, Medium and Dim.

**Tension:** a verifier saw Digital Trends say the light cannot be fully turned off [43]. However, separate claims that the PS5 bar "cannot be turned fully off" were **refuted** [6][43][31], and VGC's 2024 article on the dimming update is not resolved here. Treat "PS5 has no off option" as unconfirmed for current firmware, December 2026.

No verified source states what accessibility reviewers ask for regarding controller lights. The Can I Play That DualSense Edge review [50] and the EA Able guide [45] were rated unreliable and yielded no surviving claims.

## 9. What this means for an Outer Worlds 2 mod (inference, not evidence)

The following synthesises the verified items above with the prior file. These are design suggestions, not findings.

- **Baseline:** an identity colour matched to an in-game object has the strongest primary precedent (Transistor [37]). An analogue in OW2 would be a faction, ship or companion colour, or the equipped weapon's damage type.
- **Health:** a green-to-red ramp has the longest-standing precedent (Killzone [42]). Its exact palette was never stable even within one game, and green and red is the worst pair for red-green colour blindness. Pair the hue change with brightness or pulse so it does not depend on hue alone.
- **Magnitude:** scaling *intensity or saturation* by a value (Second Son karma [41]) is a cheaper cue than hue changes. It suits charge or cooldown readiness.
- **Events:** voice-synced pulsing [37] and alternating two-colour alarm flashes [8] are the only verified event idioms here. Keep alarm flashes within the three-flashes-per-second limit from the prior file.
- **Transport:** on PC, assume nothing about Bluetooth from Windows' own stack [22]. Users of DSX or Steam Input may also be overriding the light.
- **Option:** the platform has never offered a verified off switch, and Sony kept the light on to show power [40]. The mod should still include its own off and brightness controls. Nothing in this evidence argues against that.

## Caveats & limitations

- **Coverage.** The question asked for modern titles: Horizon, Ghost of Tsushima, Spider-Man, Returnal, Deathloop, Cyberpunk 2077, Destiny 2, Fallout, Borderlands, Avowed, The Outer Worlds 1 and 2, RE Village, GTA VI, Fortnite and Rocket League. None produced a surviving claim. Most verified evidence is 2013-2014 DualShock 4 material.
- **Source quality.** Only three numbered sources are primary and contributed surviving claims: the Transistor PlayStation Blog post [37], the DSX store page (vendor self-description) [26] and, indirectly, Microsoft's README read through [22]. Most findings rest on secondary trade press. Several verifiers had exhausted their search budget and could not run contradiction searches.
- **Fetch fidelity.** Many quotes came through model-summarised page fetches rather than raw page text. Wording, especially "exact turquoise hue" and "in perfect sync", is likely but not character-verified.
- **Pre-release versus shipped.** The GTA V and Killzone details come from pre-release demos or reporting. Shipped behaviour may differ, and Killzone reviews disagree on the palette.
- **Refuted claims are not proven false.** Many refuted items failed verification for lack of support, not because they were disproven. They include RE Village health colours, Destiny's low-health red, Alien Isolation's pulse, the GameInput player and mute LED exposure, the dualsensectl ranges, and the PS5 off-switch question.
- **No numeric values.** Nothing verified gives an RGB value, a pulse frequency, a fade duration or a brightness level in physical units.

## Open questions

- Do any current first-party or major PC titles drive the light bar, player LEDs or mute LED? Retry with gameplay footage or patch notes, not press roundups. Titles to cover: Horizon, Ghost of Tsushima, Spider-Man, Returnal, Deathloop, Cyberpunk 2077, Destiny 2, Fallout, Borderlands, Avowed, The Outer Worlds 1 and 2, Fortnite, Rocket League and GTA VI.
- What are RE Village's actual light bar health colours and thresholds, ideally from Capcom or from captured HID output?
- What did shipped GTA V on PS4 do? This covers per-character colour (Sony blog, November 13, 2014, a lead only) and the police flash rate.
- Does current PS5 firmware offer any off option for the light bar or player LEDs, or only three levels?
- What are the DualSense output-report fields for player LEDs, mute LED modes (including any hardware pulse) and light bar brightness? Check them against `hid-playstation` source and Microsoft's GameInput DualSense README. Is the report 63 or 64 bytes?
- What is the perceived brightness per hue on the DualSense light bar and diffuser, and how much battery does a bright bar cost compared with a dim one?
- Do Sony's technical requirements (TRCs) or any GDC talk set rules on light bar use, flashing or player-LED conventions?
- What do DSX, Steam Input and community mods actually map, and with what values?
- Do accessibility reviewers (Can I Play That, EA Able) ask for controller-light off switches or flash limits?

## Sources

[1] Resident Evil 3 on PS5 uses the DualSense light bar to show Jill's health — https://www.gamesradar.com/resident-evil-3-on-ps5-uses-the-dualsense-light-bar-to-show-jills-health (unreliable)
[2] Scarlet Nexus, Life is Strange True Colors reveal PS5 controller features — https://www.pushsquare.com/news/2021/05/scarlet_nexus_life_is_strange_true_colors_reveal_ps5_controller_features (secondary, 2021-05-13)
[3] PS5 DualSense features revealed for Ratchet & Clank and a lot more — https://www.tomsguide.com/uk/news/ps5-dualsense-features-revealed-for-ratchet-and-clank-and-a-lot-more (unreliable)
[4] PS5 DualSense controller features four LED lights that indicate which player number you are — https://www.gamesradar.com/ps5-dualsense-controller-features-four-led-lights-on-the-front-that-indicate-which-player-number-you-are (unreliable)
[5] The Lights On Your PlayStation 5 Controller Aren't Just Battery Indicators — https://www.bgr.com/2191746/what-playstation-5-controller-colors-mean/ (secondary, 2026-06-15)
[6] How to change PS5 controller light brightness — https://www.digitaltrends.com/gaming/change-ps5-controller-light-brightness (secondary, 2024-07-15)
[7] GTA 5 PS4 uses DualShock 4 speaker for police radio, lightbar flashes red & blue while Wanted — https://www.videogamer.com/news/gta-5-ps4-uses-dualshock-4-speaker-for-police-radio-lightbar-flashes-red-and-blue-while-wanted (unreliable)
[8] What will the DualShock 4's light bar do in Grand Theft Auto V PS4 — https://www.pushsquare.com/news/2014/11/what_will_the_dualshock_4s_light_bar_do_in_grand_theft_auto_v_ps4 (secondary, 2014-11-05)
[9] GTA 5's Special PS4 DualShock 4 Features Revealed — https://www.gamespot.com/articles/gta-5s-special-ps4-dualshock-4-features-revealed/1100-6423377/ (unreliable)
[10] The DualShock 4's speaker and lightbar make these PS4 games 100% better — https://www.gamesradar.com/games-are-way-cooler-when-played-dualshock-4 (unreliable)
[11] Grand Theft Auto 5 on PS4 Receives Exclusive DualShock 4 Features — https://gamingbolt.com/grand-theft-auto-5-on-ps4-receives-exclusive-dualshock-4-features (secondary, 2014-11-05)
[12] How to change DualShock 4 light bar color (Unreal Engine forums) — https://forums.unrealengine.com/t/how-to-change-dualshock-4-light-bar-color/468276 (forum, 2020-07-16)
[13] God Eater 3 Steam discussion (light bar) — https://steamcommunity.com/app/899440/discussions/0/3201495011987228981 (forum, 2021-12-25)
[14] Resident Evil 3 on PS5 uses the DualSense light bar to show Jill's health — https://www.gamesradar.com/resident-evil-3-on-ps5-uses-the-dualsense-light-bar-to-show-jills-health/ (unreliable, no publish date)
[15] The Last of Us Part I - Steam discussion (touchpad light strip) — https://steamcommunity.com/app/1888930/discussions/0/600765159912292972 (forum, 2024-12-18)
[16] DualSense PS5 Controller Lights Meaning [Complete Guide] — https://www.techbloat.com/dualsense-ps5-controller-lights-meaning-complete-guide.html (blog, 2026-05-20)
[17] Microsoft GameInput Unlocks More DualSense Features for Windows Games — https://windowsreport.com/microsoft-gameinput-unlocks-more-dualsense-features-for-windows-games/ (unreliable)
[18] HID: playstation: add DualSense lightbar support (v6 1/4) — https://lore.kernel.org/all/20210215152934.62e134a3@nic.cz/t/ (unreliable)
[19] Linux hid-playstation DualSense patch series cover letter (Sony, Roderick Colenbrander) — https://patchwork.kernel.org/project/linux-input/cover/20210215004549.135251-1-roderick@gaikai.com/ (unreliable)
[20] dualsensectl manual page — https://dyn.manpages.debian.org/testing/dualsensectl/dualsensectl.1.en.html (primary, 2025-09-02)
[21] The Lights On Your PlayStation 5 Controller Aren't Just Battery Indicators — https://www.bgr.com/2191746/what-playstation-5-controller-colors-mean/?zsource=aol (secondary, 2026-06-15)
[22] Microsoft GameInput 3.5 Brings DualSense's Adaptive Triggers and More Features to PC — https://beebom.com/microsoft-gameinput-3-5-brings-dualsense-features-to-pc/ (secondary, 2026-09-10)
[23] DualSense adaptive triggers on PC: what GameInput 3.5 changes — https://allthings.how/dualsense-adaptive-triggers-on-pc-what-gameinput-3-5-changes/ (secondary, updated 2026-09-11)
[24] DualSense PC gamers have been vindicated at last, as haptic support is finally here — https://www.pcgamer.com/hardware/controllers/dualsense-pc-gamers-have-been-vindicated-at-last-as-haptic-support-is-finally-here-though-no-thanks-to-sony/ (secondary)
[25] How to use the PS5 controller on PC — https://www.pcgamer.com/ps5-dualsense-controller-on-pc/ (unreliable)
[26] DSX (Steam store page) — https://store.steampowered.com/app/1812620/_/ (secondary, 2022-06-24)
[27] Hands-On: PS5 DualSense Controller Gets Rumble Over Bluetooth Via DS4Windows — https://www.tomshardware.com/news/ps5-dualsense-rumble-bluetooth-ds4windows (unreliable)
[28] PlayStation accessories for PC — https://www.playstation.com/en-gr/pc (unreliable)
[29] Linux hid-playstation patch (Roderick Colenbrander, Sony): DualSense lightbar as multicolor LED, max brightness 255 — https://lore.kernel.org/linux-input/20210117234435.180294-10-roderick@gaikai.com/ (unreliable)
[30] Linux leds patch series: multicolor LED class for DualSense lightbar (Sony) — https://lore.kernel.org/linux-leds/20210908165539.3102929-2-roderick.colenbrander@sony.com/ (unreliable)
[31] VGC: PS5 system update adds controller light dimming — https://www.videogameschronicle.com/news/the-next-ps5-system-software-update-will-let-you-dim-its-glowing-lights (secondary, 2024-02-06)
[32] TechRadar: Has the DualSense battery life gotten worse since launch? — https://techradar.com/news/has-the-ps5-dualsense-controllers-battery-life-gotten-worse-since-launch (unreliable, 2021-10-09)
[33] TweakTown: GTA 6 drains DualSense battery faster than other games — https://www.tweaktown.com/news/114984/gta-6-uses-the-ps5-dualsense-so-heavily-that-it-drains-a-full-charge-nearly-twice-as-fast-as-other-games/index.html (unreliable)
[34] Tom's Hardware: DualSense Edge review — https://www.tomshardware.com/reviews/sony-dualsense-edge (unreliable)
[35] cow-killer/dualsense-led-configurator (GitHub) — https://github.com/cow-killer/dualsense-led-configurator (primary, undated)
[36] Devs reveal their upcoming DualSense wireless controller implementations (PlayStation Blog) — https://blog.playstation.com/?p=349044 (primary, 2021-05-13)
[37] Transistor and the Secrets of DualShock 4 (PlayStation Blog) — https://blog.playstation.com/2013/10/03/transistor-and-the-secrets-of-the-dualshock-4/ (primary, 2013-10-03)
[38] DualShock 4: Guerrilla Games was Initially Skeptical of the TouchPad; Light Bar was Originally More Out — https://www.playstationlifestyle.net/2013/10/24/dualshock-4-guerrilla-games-was-initially-skeptical-of-the-touchpad-light-bar-was-originally-more-out/ (secondary, 2013-10-24)
[39] The PlayStation 4 controller: a close look at the touchpad, light bar design (GamesBeat, Toshi Aoki interview) — https://gamesbeat.com/the-playstation-4-controller-a-close-look-at-the-touchpad-light-bar-design-and-everything-else-part-4-exclusive/ (secondary, 2013-10-24)
[40] Sony built that light bar into the DualShock 4 for VR tracking (Game Developer) — https://gamedeveloper.com/design/sony-built-that-light-bar-into-the-dualshock-4-for-vr-tracking (secondary, 2014-05-08)
[41] All of the Lights: Many curious uses for the PS4 light bar (Engadget) — https://www.engadget.com/2014/11/27/all-of-the-lights-many-curious-uses-for-the-ps4-light-bar/ (secondary, 2014-11-27)
[42] What does the PS4 controller's light bar do in Killzone Shadow Fall (Push Square) — https://www.pushsquare.com/news/2013/05/what_does_the_ps4_controllers_light_bar_do_in_killzone_shadow_fall (secondary, 2013-05-04)
[43] Change PS5 controller light brightness (Digital Trends) — https://digitaltrends.com/gaming/change-ps5-controller-light-brightness (secondary, 2024-07-15)
[44] How to use accessibility settings on PS5 consoles (PlayStation support) — https://www.playstation.com/en-ca/support/hardware/ps5-accessibility-settings/ (primary, undated)
[45] EA Able: Jedi Survivor PS5 first boot accessibility guide — https://www.ea.com/able/resources/star-wars/star-wars-jedi-survivor/ps5/first-boot (unreliable)
[46] PlayStation and Accessibility (Sony) — https://www.playstation.com/accessibility/ (unreliable)
[47] PS5 accessibility features revealed (Tom's Guide) — https://www.tomsguide.com/uk/news/ps5-dualsense-features-can-be-turned-off-and-thats-a-good-thing (unreliable)
[48] Sony details new PS5 and DualSense controller accessibility settings (TechRadar) — https://www.techradar.com/news/sony-details-new-accessibility-settings-on-ps5-and-the-dualsense-controller (unreliable)
[49] PS5 and DualSense accessibility options detailed (GamesRadar) — https://www.gamesradar.com/au/ps5-and-dualsense-accessibility-options-detailed (unreliable)
[50] DualSense Edge review (Can I Play That) — https://caniplaythat.com/2023/02/14/dualsense-edge-review/ (unreliable, 2023-02-14)

---

# Our additions (session's own; built from the verified digest)

**Read this first.** The Workflow found little that is new and modern: 24 confirmed claims, mostly DualShock 4 era, none for any title in the retry list, none for player LEDs, mute LED, colour reproduction, photosensitivity applied to controllers, or PC mods. So most rules below are rated weak. Where a rule leans on the earlier file `lightbar-speaker-options.md` (not re-verified here) that is stated. "Verified" means it is in the digest.

## (a) Candidate rules for this game

| # | Rule | Evidence | Rating |
|---|---|---|---|
| R1 | An identity colour can come from an in-game object (the game's own accent colour, a weapon, a faction). | Transistor: bar matched to the "exact turquoise hue" of the weapon, per the developer's PlayStation Blog post [37]. One developer, one game, no RGB value. | moderate |
| R2 | Sync a pulse to something the player also hears or sees (voice, a ping). | Transistor "in perfect sync" with the weapon voice [37]. | weak |
| R3 | Show a graded value as a colour path, and do not rely on hue alone. | Killzone green toward red with health [42] (secondary, palette varies between reviews). Colour-blind caution is our inference: red/green is the worst pair. | weak to moderate |
| R4 | Intensity or saturation can carry a magnitude (charge, karma-like meters). | Infamous Second Son hue strength for karma [41]. One secondary source. | weak |
| R5 | Two-colour alternating flashes are a recognised alarm idiom. | GTA V blue/red police flash, pre-release reporting only [8][11]. | weak |
| R6 | Keep every flash at or under three per second. | Carried from the earlier file (WCAG 2.3.1, XAG 118, GAG). Not re-verified here and none of these standards addresses controller LEDs. | strong for the number, weak for applicability |
| R7 | Never leave the bar dark by default: the platform wants it lit as the power indicator. | Yoshida via Game Developer [40]. Developers may still change it in-game (earlier file). | moderate |
| R8 | Ship our own brightness scale and off switch. | PS5 has three system levels [6][43]; whether full off exists is unresolved. The earlier file says Sony's system has no off. Nothing here argues against an in-game off. | moderate |
| R9 | Do not assume Windows drives the bar over Bluetooth. The mod must frame Bluetooth reports itself. | GameInput 3.5 helper is USB-format only, no Bluetooth claim [22]. | moderate (engineering, not design) |
| R10 | The Sony-designed purpose is tracking, so do not expect players to treat the bar as a primary channel: pair every light cue with an on-screen or audio cue. | Ashforth, "for tracking for VR" [40]. The conclusion is our inference. | weak |

## (b) Resting-colour options

No verified source tests any resting colour for reception. Everything below is design argument.

| Option | Case for | Case against |
|---|---|---|
| **1. Game UI accent colour (identity)** | Best precedent: Transistor matched an in-game object [37]. Players learn "the light is this game". Never reads as a state, so no confusion with health or damage. | Need the accent value from game data; if it is close to a state colour (the data's pink, light blue) it will be confused. It is a mod choice, not game data. |
| **2. Health gradient** (green to red) | Longest-standing precedent: Killzone [42]. Resting colour carries information. | Red-green colour-blind unsafe unless brightness or pulse also changes. Fights the damage flashes (red physical) and green corrosion. Shows low-level state all the time, so it is the most intrusive. |
| **3. Neutral baseline that shifts toward red only at low health** | Keeps the quiet default of option 1 or 4 and uses the gradient only when it matters. Fewer simultaneous colours. No precedent beyond Killzone-style health. | Our own design. The shift needs a health value from the game. Red at low health collides with physical-damage red; separate by pulse rate and persistence. |
| **4. PlayStation player-one blue** (current mod default) | Familiar from PS4/PS5 console convention (earlier file). Zero extra work, already confirmed in play as acceptable. | It is the console's colour, not the game's, and it says nothing about the game. Close to light blue (shield projector), so those two collide. |

**Recommendation:** use option 3 with a game-accent resting colour: rest on the game's own accent colour (option 1), and only below a low-health threshold shift toward red with a slow pulse. Option 4 is the fallback if no accent value can be read; if we keep blue, move the shield projector off light blue. Offer all four as a user setting. This is our recommendation on thin evidence, so ask the IC to confirm by play.

## (c) Proposed state table

Priority 1 is highest. "Evidence" means supported by the digest; "own design" means ours. Durations are starting values to tune in play, none from a source. All keep to R6 (at most 3 changes per second), which makes cycles under 0.67 s for two-state pulses invalid, so the med kit's 0.2 s rainbow from the game's data needs checking against R6.

| Pri | State or event | Colour | Animation | Duration | Basis |
|---|---|---|---|---|---|
| 1 | Damage taken | Damage-type colour from game data | Cut in, 0.25 s hold, 0.5 s fade to the state below | 0.75 s | Concept: Hogwarts and DS4 post (earlier file); timings own design |
| 2 | Zyranium poisoning | Olive (data) | Slow pulse, data's cycle | While active | Game data; no outside evidence |
| 3 | Zyranium proximity | Sand (data) | Pulse, faster when nearer if a distance signal exists | While in zone | Game data; Subnautica/Alien Isolation distance idiom from earlier file |
| 4 | Low health | Red | Slow pulse, 1 Hz, soft sine, persistent | Below threshold (suggest 25 percent) until healed | Health colour: Killzone [42] (evidence, weak); pulse own design |
| 5 | Shield broken | Orange-white | One 0.3 s flash then a slow fade to baseline | 1 s | Own design |
| 5 | Shield recharging | Light cyan | Brightness ramp up over the recharge | Recharge time | Magnitude-by-intensity: Second Son [41] (weak); rest own design |
| 6 | Med kit | Data's rainbow | Check against R6; if 0.2 s cycle is too fast, cap or fade | 1 s | Game data; our R6 check |
| 7 | Stealth detection (spotted) | White or amber | Two flashes then hold | 2 s | Own design; two-colour alarm idiom [8] weak |
| 8 | Tactical time dilation | Pink two-state pulse (data) | Slow cycle | While active | Game data, confirmed in play |
| 9 | Shield projector | Light blue (data) | Solid | While active | Game data |
| 9 | N-ray scanner | Rainbow (data) | Cycle | While active | Game data |
| 10 | Reload or empty magazine | White | Single 0.15 s dim dip on empty | 0.15 s | Own design; no source |
| 10 | Companion ability ready | Companion colour, one soft pulse | One 0.6 s swell | 0.6 s | Charge/ready idiom adjacent to [41]; own design |
| 11 | Level up or quest update | Gold | One slow swell, then fade | 1.5 s | Own design |
| 11 | Conversation | Speaker's colour or accent | Brief pulse synced to each line | Per line | Voice sync: Transistor [37]; speaker colour own design |
| 12 | Resting | Per section (b) | Solid | Always | See (b) |

Not covered because no evidence and no design pull: vehicles, day/night, multiplayer team colour, notifications, wanted level. The player LEDs and mute LED have no verified conventions, so leave them at the platform default until the open questions are closed.
