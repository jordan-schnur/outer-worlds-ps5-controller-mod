# DualSense light bar, controller speaker and options: evidence review

Research date: 2026-12-11. Supports the design guide at `docs/dualsense-design-guide.md` (not edited). Scope: the light bar and player LEDs, the controller speaker, options and accessibility, and what Sony and developers have said about the controller overall.

## 0. Method and how to read this file

- 106 distinct pages were retrieved with usable text (the numbered list in section 7). Each carries a type: **P** primary (Sony, developer or publisher), **S** secondary (press), **C** community (forum, wiki, guide site, GitHub), **G** guideline or standard body.
- **Caveat on "read".** The fetch tool returns an extraction made by a small model against my prompt, not the raw page. Facts here are what that extraction reported. Where an extraction looked inconsistent with the search result for the same page, I say so.
- **Search-result-only claims.** Some claims appeared only in search-result summaries because the page itself returned 403, was truncated, or timed out. They are marked **[snippet]**, are not counted among the 105, and should not be treated as verified.
- **Single source.** Marked with a dagger (†). Where sources conflict, both are listed and the conflict is repeated in section 6.
- **Ratings** in section 5. Strong: two or more independent sources, at least one primary, consistent. Moderate: one primary source, or two or more secondary sources. Weak: a single secondary or community source, or inference.
- **Dates.** Sony support pages carry no date; they were fetched 2026-12-11. A date in a source list entry is the publication date shown by the page, or the date the extraction gave.
- Developer-facing Sony documentation (technical requirements, DualSense API docs) is under NDA and was not retrievable. Nothing here is from it.
- Quotes: at most one short quote per source; everything else is paraphrase.

---

## 1. Controller speaker

### 1.1 Game by game

"Conf." is my confidence that the row is accurate. Platform is PS5/DualSense unless stated.

| Game | Sound categories sent to the speaker | Options | Reception and complaints | Refs | Conf. |
|---|---|---|---|---|---|
| **GTA V** (PS4, DS4) | Police radio chatter; phone calls from the three protagonists and contacts. Pre-release reports (Nov 2014), both traced to one Gizmodo hands-on. PS5 version: no speaker source found. | None found. | None found. | [38] [39] | Moderate (one origin) |
| **GTA VI** (PS5, Nov 2026) | Sony says the integrated speaker, haptics and triggers are used throughout and are "adjustable via accessibility settings" [15]. Guide sites say a **Controller Speaker** toggle sends cop radio, phone, GPS and some mini-game audio to the speaker, and a separate **Controller Cop Scanner** toggle sends only the police scanner [100] [96]. | Two on/off switches on the Audio tab. No in-game speaker volume; volume is the PS5 system control [96] [98]. Default conflicts: one guide says Speaker On [97]; others do not say [96]. Speaker unavailable with headphones per one guide [100]. Turning it off leaves audio on TV or headset [96]. | One guide cites a battery-life test (about 4.5 h per session) and says turn the speaker off to save it; test method not described [95]†. Sony statement on what plays on the speaker is generic [94]. Which sounds play is Rockstar-unconfirmed; the category list comes from guide sites. | [15] [94] [95] [96] [97] [98] [100] | Moderate for the toggles (4 guide sites agree); no Rockstar page was retrievable |
| **The Last of Us Part I / II** | **Nothing found** for audio recorders or flashlight click. The documented DualSense feature is dialogue-as-haptics, not speaker audio. | Haptic sliders per category (section 3). | Accessibility reviewers praise dialogue haptics, find the directional haptics too weak [43]. | [12] [42] [43] | Unconfirmed for speaker |
| **Ghost of Tsushima** (PS4 DS4, Director's Cut PS5) | Wind guidance sound; sword sheathing; haiku vocals. PS5 added haptics to many of the same sounds. A Sucker Punch founder said the wind-through-the-speaker idea came from the audio lead. | None found. | PC players report the controller pulling audio away from headphones [snippet only; the Steam page returned no posts]. | [50] [51] | Strong for categories |
| **Returnal** | Scanning sweeps (sound sent to the speaker "as well", to make scanning feel physical), per Housemarque's UI/UX director. Haptic work is separate (rain, parasites, alt-fire cues). | None found for the speaker. UI and accessibility options live in normal settings with live preview. | None found. A PC player says it works fine through the DualSense on PC [67]†. | [6] [7] [67] | Strong for scan (primary) |
| **Astro's Playroom / Astro Bot** | Environmental feedback sounds (the speaker pairs with haptics). A video capture exists of Playroom's speaker output. Beyond that, rain and ice sounds come only from search summaries of reviews [snippet]. Team Asobi's head describes the controller's parts combining into one feel [snippet]. | A Stevivor preview is reported [snippet] to say the speaker feature can be turned off with vibration. | Reviewers called the speaker essential [snippet]; one noted it is a problem for playing quietly at night [snippet]. | [85] | Weak (reads gave little) |
| **Spider-Man** (Remastered, Miles Morales, 2) | Remastered: speaker is described by Steam posters as far too quiet even at maximum, on PS5 and PC (Aug 2022) [66]. Miles Morales has a **Controller Speaker** accessibility option, "allow certain sounds" [snippet; GameSpot headline plus Insomniac and Nixxes support pages, all returned 403]. Web-shot "thwips" [snippet]. Spider-Man 2 phone calls [snippet; Twinfinite 403]. | Spider-Man 2 reportedly replaces the toggle with **Functional** (only critical gameplay sounds) and **Off**, plus a speaker volume control [snippet]. Nixxes PC lists a separate Controller Speaker Volume [snippet]. | Too quiet [66]. | [66] | Weak (access failed) |
| **Horizon Zero Dawn / Forbidden West** | Forbidden West bow draw and tension sounds without headphones [snippet; Tom's Guide body unreadable]. Zero Dawn Focus scan sound on DS4 [snippet; GamesRadar page truncated]. | None found. | None found. | none retrievable | Unconfirmed |
| **Death Stranding** (PS4 DS4, Director's Cut) | BB's voice and cries. Kojima announced it as an optional setting in Sept 2019 [64]. A reviewer on the Director's Cut says BB's cries "pierce" out of the speaker and that holding the controller near the waist adds tension [37]. Odradek: nothing found. | In-game option "BB Audio through DualSense" [69]. | PC: one Steam post (May 2025) says it has been broken for most people from launch; the workaround needs a third-party tool, USB, and emulation that costs haptics or triggers [69]†. | [37] [64] [69] | Strong for BB |
| **Resident Evil 4 remake** | Radio and codec calls (director Ampo: you hear the radio coming through the controller's speaker) [10]; the call has a crackle as if processed through a radio; weapon switching and loading sounds; reload sounds [10] [45]. RE Village and other RE titles: nothing found for speaker. | None found. | None found for RE4. | [10] [45] | Strong for radio |
| **Alien: Isolation** (PS4) | Light bar syncs to the motion tracker ping (section 2). Speaker: **unconfirmed**. The Shacknews page does not say the speaker is used (one commenter only hoped for it). A search summary says one outlet claimed frantic beeping from the speaker [snippet]. | None found. | None found. | [52] | Unconfirmed |
| **Cyberpunk 2077** | PS5 1.5 patch notes (Feb 2022): the controller speaker is used for holocalls, text messages and "everything that happens in V's head" [41]. | PC (patch 2.1 era): players say an in-game option exists to play some sounds through the controller [snippet; the Steam thread returned no posts]. | PC: a GOG player (Dec 2023) says the speaker has been silent for calls since 2.1, then that it is there but very quiet [70]†. A Steam poster [snippet] said disabling the controller-speaker option fixed game audio jumping to the controller. | [41] [70] | Strong for categories |
| **Red Dead Redemption 2** | Nothing found. A PC mod uses DSX for light bar status; no speaker. | n/a | n/a | none | Unconfirmed |
| **Call of Duty** | Vanguard's Sledgehammer post mentions no speaker [14]. No speaker use found in any title searched. | Trigger effects toggle live in Settings [14]. | n/a | [14] | Unconfirmed |
| **Destiny 2** | Nothing found. PS5 launch reviews reportedly say it uses no DualSense features [snippet, 2021]. PC native DualSense support arrived in 2.27 with no detail given [105]. | n/a | n/a | [105] | Unconfirmed |
| **Fallout 4 / Fallout 76** | Nothing found for Pip-Boy or holotapes on any controller. The Fallout 76 PS5 store listing shows vibration only [snippet]. | n/a | n/a | none | Unconfirmed |
| **Deathloop** | Julianna's taunts "through your personal radio"; bullets passing by; the click of an empty weapon [8]. | Disable in the game menu [snippet; Gamepur 403]. | If the speaker is off in PS5 settings players cannot hear Julianna, and the game does not warn or reroute [snippet; Gamepur 403]. The single most useful complaint for our design. PC lacks the speaker route per community summaries [snippet]. | [8] | Strong for categories; weak for complaint |
| **Control** | No speaker or light bar use found. DualSense support called "good but not exceptional" with minimal trigger use [87]. | n/a | n/a | [87] | Unconfirmed |
| **Ratchet & Clank: Rift Apart** | Picking up bolts plays a quiet sound with a haptic pulse per bolt [88]. A search summary credited weapon-fire audio to Rift Apart [snippet]; the Game Informer read attributes weapon fire and switch audio to Gundam Battle Operation 2 instead [88]. A Steam poster lists phantom dash, weapon sounds, a low-health alert and hoverboard gliding as speaker sounds [68]†. | In-game options exist; one poster says the speaker is off by default [68]†. | PC: speaker silent for some even with USB and firmware current; works for Astro Bot [68]. | [88] [68] | Moderate (bolts) |
| **Hogwarts Legacy** | Without headphones: the soft flap of a hippogriff's wings and spell effects; effects are on the controller's right side [9]. | None found. | PC (May-Aug 2023): no speaker output reported; speaker and light changes not working; Windows sound device workaround [65]. | [9] [65] | Strong for categories |
| **Alan Wake 2** | Nothing found for speaker (PSU article returned 403; search summaries mention rain haptics only). | n/a | n/a | none | Unconfirmed |
| **Dead Space remake** | Isaac's RIG cues: item pickups, stasis energy refill, locator use [11]. A flatlining heart monitor if you fail to reach safety [47]. | Only the system trigger intensity is mentioned [48]. | Motive warns the game is almost too scary with headphones at night [46] (about audio, not the speaker). | [11] [46] [47] [48] | Strong (primary) |
| **Stray** | The cat's meow, plus a sleeping cat's snoring or purring via speaker and haptics [49]. | None found. | None found. | [49] | Moderate |
| **The Outer Worlds 1** (PS4/PS5) | Nothing. Store lists vibration (PS4); Spacer's Choice Edition adds adaptive triggers and haptics by weapon type [21] [snippet]. No speaker or light bar mentioned. | n/a | n/a | [21] | Nothing found |
| **The Outer Worlds 2** (PS5) | Store page: vibration supported; accessibility list says playable without vibration and without adaptive trigger effect, and audio cues can be conveyed by vibration [23]. No speaker or light bar listed. Store pages do not enumerate light bar or speaker for any game, so absence is not evidence. | Vibration off; trigger effect off [23]. | None found. | [23] | n/a |
| **Avowed** (PS5, Feb 2026) | Speaker: nothing found. | Max controller vibration intensity raised from 1.0 to 2.0 in the PS5 day-one patch [93]. | Reviews conflict on DualSense depth (section 6) [91] [92]. | [91] [92] [93] | n/a |
| **Others seen** | Ghostwire: Tokyo, otherworldly voices [5]. Gundam Battle Operation 2: weapon fire and weapon-switch audio [5]. FF7 Rebirth (PC): character voice lines through the speaker [67]. Transistor: speaker not used at launch, "looking into that" [19]. Killzone: Shadow Fall: audio logs through the speaker and can be turned off [snippet: Trusted Reviews, T3, GamesBeat]. | FF7R PC: in-game volume at maximum still too quiet; Windows volume suggested [67]†. | | [5] [19] [67] | Mixed |

### 1.2 Headphones and routing

- PS5 keeps **Headphones** and **Controller Speakers** volumes separate (Settings > Sound > Volume, also Control Center > Sound). The mute button silences mic and speaker together [2].
- Hogwarts Legacy documents the speaker extras as a no-headphones feature [9]. GTA VI's speaker is said to be unavailable with headphones [100]; turning the speaker off keeps audio on TV or headset [96]. Deathloop: one report says plugging a headset sends everything to the headset [snippet; Gamepur].
- **PC**: plugging a DualSense into a PC often makes it the default Windows output, pushing the whole game mix to the speaker. Corsair gives per-session and Device Manager fixes [71]. Forum reports (Jedi: Survivor, Ghost of Tsushima) describe headphone-jack audio stopping or the controller hijacking output [snippet; EA forum 403].
- Several PC reports say the speaker produces nothing in games that do support it (Hogwarts, Cyberpunk, Rift Apart, Death Stranding) [65] [70] [68] [69]. USB appears to be required for speaker audio [69] [76] [78].

### 1.3 Technical limits

- **Driver size and frequency range: not found.** iFixit sells a replacement speaker (about $15) without dimensions [75]; teardowns retrieved do not cover the speaker [74].
- **DS4**: mono speaker, three-LED light bar, per a teardown spec write-up [snippet]. A 2013 opinion piece doubted a speaker that small could do more than add a gimmick, and gave no specs [72].
- **DualSense**: community reverse engineering describes the audio device as USB-only, 4 channels at 48 kHz (channels 3 and 4 drive the haptics, channels 1 and 2 feed the headphone jack), with a mono speaker that plays channel 2 [78]†. A different community write-up (SensePost, 2020) says the speaker ran in stereo mode over USB [73]†. These conflict; the physical driver count is not established. A TypeScript library documents a MediaTek DSP, a Realtek ALC5524 codec and an ALC1016 class-D amplifier [77]†, and says audio devices exist only over USB, not Bluetooth [76]†. All unofficial.
- **Sony platform changes**: a March 2024 PS5 update let the controller speaker play louder with more clarity, and put speaker volume in the Control Center [44].

### 1.4 Praised and criticised patterns

**Praised or well received**
1. Diegetic, "this is coming from a device in your hand" sounds: radio, codec and phone calls (RE4, Deathloop, Cyberpunk, GTA V/VI), a suit computer (Dead Space), a baby carried at the waist (Death Stranding). [8] [10] [11] [37] [41] [45]
2. Short feedback cues paired with a haptic pulse (bolt pickups, scan sweeps). [7] [88]
3. A way to disable the category: BB audio option, GTA VI's two toggles, Miles Morales and Spider-Man 2 options [snippet], Deathloop's menu option [snippet]. [64] [69] [96] [100]

**Criticised or problematic**
1. Too quiet: Spider-Man Remastered, FF7 Rebirth on PC, Cyberpunk on PC. [66] [67] [70]
2. Too loud or annoying: Digital Trends calls the speaker more annoying than useful and recommends turning it off [36]; a Steam poster says it was obnoxiously loud in Demon's Souls [66].
3. Silent, no fallback: Deathloop's Julianna goes missing if the speaker is disabled at system level [snippet]; Cyberpunk, Hogwarts, Rift Apart and Death Stranding on PC. [65] [68] [69] [70]
4. No in-game volume (GTA VI relies on the system slider). [96] [98]
5. Late-night play: reviewers note speaker sound can be a problem when playing quietly [snippet]; Motive warns about night play with headphones in general [46].
6. Battery: single report on GTA VI [95]†.

---

## 2. Light bar and player LEDs

### 2.1 Game by game

| Game | What colour or animation means | Options | Reception | Refs | Conf. |
|---|---|---|---|---|---|
| **GTA V** (PS4, DS4) | Flashes red and blue during a police chase (pre-release, from Gizmodo) [39] [38]. A 2024 explainer says it flashes **red and white** when pursued [40]. | None found. | None found. | [38] [39] [40] | Moderate; colours conflict |
| **GTA VI** (PS5) | Guide sites list a **Light Bar Effect** option (default on per guide sites) and say it mimics police lights [snippet]; RetroBroker lists the option without detail [98]†. Sony's blog does not mention the light bar [15]. | Light Bar Effect [98]†. | One X post praises red in a search area [snippet]. | [15] [98] | Weak |
| **The Last of Us I/II** | Nothing found. | n/a | n/a | none | Unconfirmed |
| **Resident Evil 3 remake** (PS5/PS4) | Health: green fine, yellow injured, red near death [snippet: GamesRadar, WeGotThisCovered; both pages truncated on read]. | None found. | None found. | none retrievable | Weak (snippet) |
| **Resident Evil 4 remake** | The controller lights up in dark scenes and shows remaining health, per the director [10]. | None found. | None found. | [10] | Moderate |
| **Resident Evil Village** | A search summary says the BGR article reports a health colour scheme [snippet]; the BGR page as read says nothing of Village health. The design guide's rule 16 rests on this. | n/a | n/a | [101] | Unverified |
| **Horizon, Ghost of Tsushima, Spider-Man, Returnal, Deathloop, Cyberpunk 2077, Destiny 2, Fallout, Borderlands** | **No light bar behaviour found for any of them.** Returnal's own health cue list does not include the light bar [7]. Cyberpunk 1.5 patch notes do not mention it [41]. A Borderlands elemental-colour claim appears in a search summary but no page supports it [snippet]. | n/a | n/a | [7] [41] | Unconfirmed |
| **Fortnite, Rocket League** | A search summary said Fortnite split-screen uses controller colour to identify controllers and Rocket League turns white on a win [snippet]. Nothing read. | n/a | n/a | none | Unconfirmed |
| **Call of Duty** | Black Ops 4 Blackout beta (PS4): the light bar takes the player's squad colour [63]. Other CoD titles: nothing found. | None found. | None found. | [63] | Moderate (one title) |
| **Killzone: Shadow Fall** (PS4) | Health: green shifts toward red as health drops; a health pack returns it to green. Described by Sony's Shuhei Yoshida to Edge from a demo [53] [54]. | None found. | Light bar already controversial at the time (below). | [53] [54] | Strong (primary via two outlets) |
| **Alien: Isolation** (PS4) | Flashes in sync with the motion tracker ping, faster as the alien nears (Creative Assembly's Alistair Hope, via Sony's blog, 2014-03-26) [52]. | None found. | A search summary says TechRadar found it frightening in the dark [snippet]. | [52] | Strong (developer quote) |
| **The Outer Worlds 1 / 2** | Nothing public. Store lists do not enumerate light bar behaviour for any game. | n/a | n/a | [21] [23] | n/a |
| **Avowed** (PS5) | "Some lightbar support" per RPG Site, not described [91]†. | n/a | n/a | [91] | Unconfirmed |
| **Hogwarts Legacy** | Baseline: house colours; the light bar flashes for spells and damage [9]. | None found. | PC (2023): several players say the light does not change with spells [65]. | [9] [65] | Strong |
| **Star Wars Jedi: Survivor** | Matches the lightsaber colour the player chose [13]. | None found. | None found. | [13] | Moderate |
| **Subnautica: Below Zero** | The light strip pulses faster as the player nears a resource with the metal detector (Unknown Worlds) [5]. | None found. | None found. | [5] | Moderate |
| **Life is Strange: True Colors** | Shows the colour of the emotional aura of the person in focus (red, purple, blue, gold, per Game Informer) [5] [88]. | None found. | None found. | [5] [88] | Moderate |
| **Transistor** (PS4) | Pulses in the weapon's turquoise in time with the voiceover (Supergiant's creative director: a couple of hours of engineering). [19] [55] | None found. | Positive player response (developer's account). | [19] [55] | Moderate (developer) |
| **Others in one explainer** | The Witcher changes with the weapon; God of War turns red when the character is dying [40]†. | | | [40] | Weak |
| **Console menu** | Player colours at pairing (blue, red, green, pink for players 1 to 4 on DS4) [40]; orange for low battery or charging; solid white and blinking blue per a 2026 explainer [101]. | | | [40] [101] | Moderate |

### 2.2 Sony guidance and conventions (public only)

- **DualShock 4 (2013).** Sony's launch post says the light bar's colours match the character in a game so players can be told apart, and can show events such as damage [17]. Shuhei Yoshida told players developers can turn the light off in-game even though the system cannot [60]. The light bar was built for camera and VR tracking (designer Jed Ashforth, 2014) [59].
- **Why it cannot be turned off.** Yoshida: it must stay on, even dim, because it is the only way to see the controller is switched on [59]. The controller light bar cannot be turned off, and Sony chose to add dimming instead [58]. Complaints before dimming: bothersome in dark rooms, reflection off TVs [61] [62], battery worry [snippet].
- **What Sony changed.** PS4 system software 1.70 (April 2014) added **Bright (Standard), Medium, Dim**, in Settings > Devices > Controllers [56] [57] [25]. The stated reason was screen glare [57].
- **DualSense (2020).** The light bar moved to the sides of the touchpad [3]. Sony's PS5 support page names the setting **Brightness of Controller Indicators** and lists no levels [1]; press confirms Bright, Medium, Dim and no off [32]. The DualSense Edge has its own setting [1].
- **Player indicator LEDs.** Four small LEDs under the touchpad show the player number: player three sees three lit [102]. A reader comment says player one's light is the centre one [102]†. On DS4, player colours are blue, red, green, pink [40]. DualSense light bar colour per player is not verified (the search summary said blue, red, green, purple; the BGR page as read does not list them) [101].
- **No public Sony light bar design guidelines or developer requirements were found** (Sony's partner documentation is behind an NDA).
- **Photosensitivity.** None of these standards address controller LEDs; they address screen content. Applying them is analogy. WCAG 2.3.1: content passes if it has no more than three flashes in any one second, or the flashing area is below a threshold (a small fraction of a 10-degree field); red flashes use a stricter definition [26]. Xbox XAG 118 flags more than about three flashes per second over about 20 percent of the screen, red flashes separately, and lower-intensity flashing if sustained [27]. Game Accessibility Guidelines flag more than three flashes per second over 25 percent of the screen or any flashing sequence over 5 seconds, advise a warning and an option to turn flashing off, and say not to call a setting "epilepsy safe" [29]. A small light bar is far below the area thresholds, but it sits in a dark room in peripheral view, which no source tests (**unverified**).

---

## 3. Options and accessibility

### 3.1 PS5 system settings, stated exactly

Source: Sony support page "General controller settings on PS5 consoles" [1], plus the PS5 audio page [2]. Path on the Sony page: **Settings > Accessories > Controller (General)**. Some press guides give Accessibility > Controllers [33] [34]; Sony's page does not.

| Setting (Sony's name) | What Sony says | Levels |
|---|---|---|
| **Volume (Speaker for Controller)** | Adjusts speaker volume; also applies to DualSense Edge and DualShock 4 | Sony's page lists no levels. Separate Headphones and Controller Speakers volume sliders sit in Settings > Sound > Volume and Control Center > Sound [2]. |
| **Vibration Intensity** | Strength of DualSense vibration; also PS VR2 Sense and DS4; per profile on Edge | Sony lists no levels. TechRadar (2023): Weak, Medium, Strong (standard), Off [33]. |
| **Trigger Effect Intensity** | Strength of trigger effects in supported games; also PS VR2 Sense; per profile on Edge | Sony lists no levels. TechRadar (2023) and PowerPyx (2020): Strong (default), Medium, Weak, Off [33] [34]. Digital Trends (2024): Strong, Medium, Off [35]. |
| **Brightness of Controller Indicators** | Brightness of indicator lights; also DS4; Edge has its own under Accessories > DualSense Edge | Sony lists no levels. Android Central (2020): Bright (standard), Medium, Dim; cannot be turned off [32]. |
| Communication Method; Press and Hold Delay; device software | Not relevant here | |

**Resolution of the level-name conflict from the first pass.** The first pass listed one source with four levels and one with three. Sony's own page names no levels, so the conflict cannot be settled from a primary source. Two retrieved sources (TechRadar 2023, PowerPyx 2020) list Weak; one (Digital Trends 2024) omits it. The best-supported reading is four levels: Strong (default), Medium, Weak, Off. Treat this as press-level evidence.

Other platform behaviour:
- Sony's accessibility page says button assignments, vibration intensity and trigger effect intensity can be customised, and that using a second controller in assist mode automatically turns off haptics, adaptive triggers and the motion sensor on the controller in assist use [4].
- Sony said in October 2020 that players could reduce or disable the force of haptic feedback and adaptive triggers, reported via PlayStation Universe and SVG [83] [84].
- PowerPyx reports the trigger effect is forced to Weak while the controller microphone is in use [34]†.
- The PS4 controller manual lists light bar brightness and speaker volume under Settings > Devices > Controllers [25].

### 3.2 What well-regarded implementations expose

| Game | Options | Ref |
|---|---|---|
| The Last of Us Part I | Vibration 1 to 100 sliders per category (Menu, Melee, Gunshots and Bow, Enemy Attacks, Cinematics, Speech to Vibrations), on/off; Combat Vibration Cues; Ledge Guard; dialogue haptics with its own intensity | [12] |
| Call of Duty: Vanguard | Adaptive trigger features turn on and off in real time in Settings; tuned at the trigger's break point per weapon | [14] |
| Death Stranding Director's Cut | Adjustable trigger resistance in options; play without the adaptive trigger effect | [22] |
| Deathloop | Menu option for the speaker [snippet] | none |
| Spider-Man Miles Morales / 2 | Controller Speaker; SM2: Functional or Off, plus volume [snippet] | [snippet] |
| Death Stranding PS4 | "BB Audio through DualSense" option | [64] [69] |
| GTA VI | Vibration and Haptics Strength (0 to 10 per RetroBroker), Adaptive Triggers Resistance and Vibration as separate toggles, Controller Speaker, Controller Cop Scanner, Light Bar Effect, no speaker volume. Sony says speaker, haptics and triggers are adjustable via accessibility settings | [15] [98] [100] |
| The Outer Worlds 2 | Playable without vibration; playable without adaptive trigger effect; audio cues available through vibration | [23] |
| Avowed PS5 | Controller vibration intensity max 2.0 in Controller Settings | [93] |
| Returnal | Accessibility options live in regular settings; changes preview in the menu | [7] |
| Xbox guidelines | Players can turn haptics off and adjust strength; haptics must never be the only channel | [28] |
| Game Accessibility Guidelines | Offer at least a toggle even if the platform has one, and a slider; separate haptic types adjustable independently, like volume sliders | [30] |
| IGDA GASIG | Missing in-game toggles leave RSI and carpal tunnel players unable to play; system-level off and adjustable intensity recommended | [31] |

### 3.3 Accessibility reviews and motor concerns

- **Dialogue haptics (TLOU I).** Naughty Dog's game director described it as a prototype that tested well, so deaf players can feel how a line is delivered [12] [42]. Push Square collected reactions: a blind accessibility creator liked it; Can I Play That's editor-in-chief (deaf) called feeling tone and cracks in a voice incredible but found the directional haptics too weak to read surroundings; another blind tester wanted Ledge Guard alerts to be customisable; a consultant noted the 30-metre Ledge Guard range [43].
- **Trigger resistance and motor accessibility.** AbleGamers' Greg Haynes warned that the new trigger feedback could injure players with muscle and joint problems [84]. Sony responded with system-level reduce/disable [83] [84]. A Kotaku writer found trigger fatigue after about an hour of Call of Duty multiplayer and turned the features off [103]. Activision's own newsroom cites the Cold War setting for turning off trigger haptics as helpful to disabled players [104]. A Digital Trends RE4 piece reports repeated heavy trigger pulls in Rift Apart as painful [45].
- **Family Gaming Database and Can I Play That pages themselves** returned 403 or were not found; their material above comes via Push Square and other outlets. AbleGamers' own pages were not retrieved.

---

## 4. Sony and developer statements

### 4.1 Sony statements retrieved

- **Introducing DualSense** (PlayStation Blog, 2020-04-07, Hideaki Nishino, then SIE platform business head): light bar moved from the top to the sides of the touchpad; microphone array for quick chat; haptics (a car slowly through mud) and adaptive triggers (drawing a bow); the aim is for the controller to feel like an extension of the player. The post does not mention the speaker. [3]
- **DualShock 4 Revealed** (PlayStation Blog, 2013-02-20, Shuhei Yoshida): light bar colours match the character and can show damage; the speaker plus headset jack carries high-fidelity effects. [17] The accompanying video post, "DualShock 4: Developers Speak" (2013-04-25), carries no transcript. [18]
- **Devs reveal their upcoming DualSense implementations** (PlayStation Blog, 2021-05-13): the round-up that names Ghostwire (speaker voices), Gundam Battle Operation 2 (weapon audio on the speaker), Subnautica (light bar pulses), Life is Strange: True Colors (light bar emotions). [5]
- **Per-game "how we used DualSense" posts**, all retrieved: Returnal, Returnal UX, Deathloop, Hogwarts Legacy, RE4, Dead Space, Jedi: Survivor, Vanguard, TLOU I accessibility, GTA VI. Refs [6] [7] [8] [9] [10] [11] [13] [14] [12] [15].
- **Sony product page** (DualSense accessories): calls out adaptive triggers and haptics, calls the light bar "reimagined" with no specifics, and does not mention the speaker or microphone; notes PC haptics and triggers may need USB. [106]

### 4.2 Talks and interviews

| Item | Speaker / interviewer | Date | What was verified | Link |
|---|---|---|---|---|
| **"Feel the World: The DualSense Experience Behind 'ASTRO BOT' (Presented by Sony)"**, GDC 2025 | Masayuki Yamada, Sony Interactive Entertainment | GDC 2025 (March 2025). The GDC Vault page gives no date or duration. A search summary of the schedule gave a Thursday 2:30 to 3:00 PM slot; the schedule page returned 403 | **Exists.** Audio track. Abstract: how haptics and adaptive triggers give tactile feedback for ground textures, power-up abilities and physical objects; how in-game data is converted to feedback with custom tools and workflows; the DualSense's characteristics; footage next to the waveforms. The page carries a free-content tag; whether video or slides are public was not stated and I did not play it. Nothing about the speaker or light bar in the abstract. This **resolves the first pass's "could not verify"** | https://gdcvault.com/play/1035347/Feel-the-World-The-DualSense [24] |
| "The Making of 'ASTRO BOT'", GDC 2025 | Nicolas Doucet, Team Asobi | reported 2025-03-21 | Coverage says the team deliberately limited inputs despite 18 buttons. No speaker or light bar content found | https://www.gamedeveloper.com/design/-it-s-okay-to-make-a-small-game-astro-bot-director-nicolas-doucet-says-tiny-ideas-contain-huge-potential [82] |
| "Rapid and Creative Gameplay Prototyping in 'ASTRO BOT'" | Masayuki Yamada | GDC 2025 per a search summary | Title only [snippet]; no page retrieved | none |
| Team Asobi interview on haptic design | Doucet to CGMagazine | 2020-12-22 | Haptic moments planned like pacing in film; overlapping effects were prioritised and cross-faded so they did not blur; triggers used for focused moments. No speaker or light bar content | [80] |
| Astro Bot at Summer Game Fest | Doucet to IGN via TechRadar | 2024-06-13 | Trigger pressure that changes over time; aim of pushing DualSense "to a new level". No speaker content | [81] |
| Astro Bot design philosophy | Toshimasa Aoki, SIE, in a PlayStation Blog piece | 2024-09-09 | New features are added to create new experiences; prototype tests with Team Asobi | [16] |
| Returnal haptic pillars | Gregory Louden (Housemarque), Harvey Scott (sound designer, PlayStation Studios Creative Services) | 2021-05-13 | Immersion, communication and power; strongest haptics kept for the greatest threats | [6] |
| Returnal UX | Johannes Koski, Housemarque UI/UX director | 2021-05-11 | Scanning sounds also go to the controller speaker | [7] |
| Mark Cerny | Wired and "Road to PS5" | 2020 | **Nothing first-hand retrieved.** The Wired page is blocked to the tool; search summaries describe adaptive triggers and haptics only secondhand. No Cerny statement on the speaker or light bar was found | none |
| Engineering write-ups from Sony R&D (Yukari Konishi, haptic waveform design) | Sony R&D | 2020 | Search summary only | none |

### 4.3 Postmortems and design write-ups about speaker or light bar decisions

None retrieved on GDC Vault or elsewhere. The closest developer accounts: Supergiant's Transistor light bar (and "looking into" the speaker) [19] [55]; Housemarque's scan sound on the speaker [7]; Creative Assembly's motion tracker light bar [52]; Sucker Punch's wind-on-speaker anecdote [51]; Kojima's BB announcement [64].

### 4.4 Hardware design direction

Press on the DualSense reveal covers haptics replacing rumble, adaptive triggers, the new mic, and the player LEDs [79] [102]. No retrieved Sony statement explains why the speaker or light bar changed shape beyond the move of the light bar [3].

---

## 5. Implications for our game (candidate rules)

The owner requirement stands: the speaker plays only specific diegetic sounds, never the general game mix. "Evidence" cites section 7 numbers. Ratings follow section 0. These are candidates for the guide, not decisions.

### 5.1 Speaker allowlist

| # | Candidate rule | Evidence | Rating |
|---|---|---|---|
| S1 | **Radio, comms and calls** are the first allowlist category (ship radio, scanner, companion comms). | Played through the speaker in GTA V/VI, RE4, Deathloop, Cyberpunk, Dead Space (RIG), BB in Death Stranding. [8] [10] [11] [15] [37] [38] [41] [45] [96] | **Strong** |
| S2 | Give comms a processed, band-limited sound so it reads as coming from a device. | RE4's call is described as processed through a radio [45]; the speaker is small and mono-class [72] [78] | Weak (one description; engineering inference) |
| S3 | **Gadget cues** (scanner ping, detector, locator) are good candidates when each is short and tied to a held or worn device. | Returnal scan sweeps [7]; Dead Space locator and RIG cues [11] | Moderate |
| S4 | **Pickups** as short confirmations, only if the owner wants them and they stay quiet. | Ratchet bolts [88]; Dead Space item pickups [11]. No evidence about annoyance at high frequency | Moderate for the category; weak for tuning |
| S5 | **Audio logs and recordings** are plausible because they are "a device in the hand", but long speech on a small speaker is the weakest fit. | Killzone: Shadow Fall audio logs [snippet]; voice lines too quiet in FF7 Rebirth PC [67]; no TLOU confirmation | Weak |
| S6 | **Do not route** weapon fire, spells, ambience, footsteps, UI sounds, or music. | Common in games (Gundam, Hogwarts, Tsushima, Astro) [5] [9] [50], but it is the owner's exclusion, and the first pass cites a latency report for whistles (not re-verified). Deathloop's empty-weapon click shows a mechanical cue can work, so any exception is the owner's call [8] | Evidence shows it is used; **exclusion is the owner's rule**, not evidence |
| S7 | **Never route the game mix, and never change the Windows default output.** | The failure mode is documented: plugging in makes the controller the default output [71]; Cyberpunk, Ghost of Tsushima player reports [snippet]; the owner requirement | **Strong** |
| S8 | When the speaker route is off or unavailable (headphones, no USB, user setting), **fall back to the normal mix for comms**, so a mission-relevant line is not lost. | Deathloop's lost Julianna lines [snippet]; GTA VI says disabling the speaker keeps the audio on TV or headset [96] | Moderate |
| S9 | Provide a **master speaker switch plus a per-category switch** (at least radio versus everything else). | GTA VI's separate Cop Scanner toggle [96] [100]; Miles Morales and Spider-Man 2 [snippet]; BB option [69]; XAG 110 reasoning for categories [30] | Moderate |
| S10 | Provide an **in-mod speaker volume and ceiling**, independent of the PS5 system slider (which a PC mod may not see). | Quiet complaints [66] [67] [70] and loud complaints [66] [36]; GTA VI lacks one [96]; Spider-Man 2 and Nixxes volume [snippet] | Moderate |
| S11 | **Default**: enable allowlisted comms once the speaker route works, and let the player turn it off. The first pass says default off. | Shipped games treat it as on by default (GTA VI per one guide [97]; Deathloop design [8]); Digital Trends opinion urges turning it off [36]. A mod on PC is not a console launch; owner's call | Weak either way |
| S12 | Short, non-looping cues only. | A looping sleeping-cat sound exists in Stray but is a one-off gimmick [49]; no source recommends loops | Weak |
| S13 | Require USB for speaker audio and report clearly when not available. | Community docs say audio is USB-only [76] [78]; BB fix needs USB [69]; many PC "silent speaker" reports [65] [68] [70] | Moderate |
| S14 | Do not rely on knowing whether headphones are in use. | Hogwarts frames speaker extras as no-headphones [9]; GTA VI says unavailable with headphones [100]; but a PC mod may not receive that signal (unverified) | Weak |

### 5.2 Light bar states

The game's own data names: `MedKit`, `NRayScanner`, `ShieldProjector`, tactical time dilation, `ZyraniumPoisoning`, `ZyraniumProximity`, `DamageLightBarData`, `TwoStateCycle`, `LightBarStates`. The evidence below is about the pattern, not those assets.

| # | Candidate rule | Evidence | Rating |
|---|---|---|---|
| L1 | **Damage**: a brief flash that returns to the prior state. | Hogwarts flashes for damage and spells and returns to house colours [9]; Yoshida's launch description includes damage [17]; Killzone health colour [53] | **Strong** for the concept; timing is ours |
| L2 | **Hazard proximity** (`ZyraniumProximity`) and **scanner**: pulse rate rises with nearness. | Subnautica: Below Zero pulses faster near a resource [5]; Alien: Isolation flashes faster as the alien nears [52] | **Strong** |
| L3 | **Active gadget** (`NRayScanner`, `ShieldProjector`): steady colour that matches the item while active. | Jedi: Survivor lightsaber colour [13]; Transistor weapon-colour pulses [19] [55] | Moderate |
| L4 | **Baseline colour** when nothing is active: a fixed identity colour, reset after any state. | Hogwarts house colours baseline [9] | Moderate |
| L5 | **Health or status** (`MedKit` use, `ZyraniumPoisoning`): a colour for state, not a flash. | Killzone, RE3 (snippet), RE4 [10] [53]; no source for poison or stealth specifically | Moderate for health; **weak for poison** |
| L6 | **Time dilation**: a distinct slow cycle. | No game evidence found | Weak (ours) |
| L7 | **Priority** damage over hazard over gadget over baseline. | Hogwarts layering [9]; otherwise ours | Weak |
| L8 | **Flash limits**: no more than three transitions per second as an upper bound, prefer slower, and no sustained red alternation. | WCAG, XAG 118 and GAG all use three per second [26] [27] [29]; the thresholds are for screen area, so applicability to a light bar is by analogy | Strong for the number; **weak for applicability** |
| L9 | **Avoid police-style alternating red and blue strobing.** | GTA V does it [39] [38] but its colours are disputed [40]; red flashes get a stricter definition [26] [27] | Weak |
| L10 | **In-mod off switch and brightness scale.** The system cannot turn it off; games can. | Yoshida: developers may disable it in-game [60]; the system keeps it on [59]; PS5 offers only Bright, Medium, Dim [32]; GTA VI lists a Light Bar Effect option [98]† | **Strong** for an in-game off |
| L11 | Never let the light bar be the only signal. | XAG 110's rule about haptics generalises [28]; no source tests colour-only cues | Weak (analogy) |
| L12 | Respect the dark-room tradeoff: some players want it for atmosphere, others find it bothersome. | Complaints [58] [61] [62]; developers praise dark-room effect [10] | Moderate |

### 5.3 Options

| # | Candidate rule | Evidence | Rating |
|---|---|---|---|
| O1 | Four independent controls, each with an off value: trigger strength, vibration strength, light bar (brightness and off), speaker (volume and off, plus per-category). | [1] [15] [28] [30] [98] | **Strong** |
| O2 | Apply changes live. | Vanguard [14]; Returnal previews settings [7] | Moderate |
| O3 | Provide a single "all haptics and triggers off" switch for motor accessibility. | Sony assist mode [4]; Sony's reduce or disable statement [83] [84]; AbleGamers warning [84]; XAG 110 [28]; fatigue reports [103] [104] | **Strong** |
| O4 | Make each strength level feel different. | First pass cites a Battlefield report; I did not re-verify it. XAG 110 requires adjusting across a spectrum [28] | Weak (not re-verified) |
| O5 | Carry nothing only on haptics, light or speaker. | XAG 110 [28]; TLOU reviewers found directional haptics too weak [43]; TOW2's store list says audio cues are also offered through vibration [23] | **Strong** |
| O6 | Honour the game's own settings (`bControllerRumbleEnabled`, `bControllerAdaptiveTriggersEnabled`, `bControllerLightBarEnabled`) as well as ours; either off means off. | First-pass rule 29; no external evidence | Weak (ours) |
| O7 | Offer per-category haptic scaling only if cheap. | TLOU has six categories [12]; GAG says separate haptic types should be separately adjustable [30] | Moderate in principle; costly |
| O8 | Do not cap vibration too low. Obsidian raised Avowed's maximum vibration intensity from 1.0 to 2.0 on PS5 [93]†. | Single patch note; may reflect an authoring scale | Weak |
| O9 | Document that PS5 system settings do not reach PC; the mod needs its own. | Sony's settings are console features [1]; how a PC session sees them is not documented in anything retrieved | Weak (unverified) |

---

## 6. Conflicts and unverified items

### 6.1 Conflicts

1. **Trigger Effect Intensity levels.** Four levels, with Weak [33] [34], versus three, without Weak [35]. Sony's page lists none [1]. Unresolved by primary source.
2. **Speaker setting form.** Sony's page names **Volume (Speaker for Controller)** [1]. Digital Trends (2024) describes a **Controller Speaker toggle** under Controller (General) [36]. Not reconcilable from what was read.
3. **GTA V light bar colours.** Red and blue (Push Square and Gameranx, 2014, preview) [39] [38]; red and white (SlashGear, 2024) [40].
4. **GTA VI speaker default and contents.** One guide says Speaker On, Cop Scanner Off [97]; others do not give defaults [96] [100]. Contents differ: cop radio, phone, GPS, mini-game audio [100], versus only the scanner as a separate toggle [96]. RunOnConsole describes a different PS5 menu ("Headset (Controller)", "Standard") that matches no other source [99]. Treat all guide sites as low reliability.
5. **Avowed DualSense depth.** TechRadar (2026-03-06) praises the integration of adaptive triggers and haptics [92]; RPG Site (2026-02-17) says no haptics beyond default rumble and "some lightbar support" [91]. Not resolved.
6. **DualSense speaker channel layout.** Stereo mode per SensePost [73]; a single mono speaker on channel 2 per community docs [78].
7. **Rift Apart speaker contents.** A search summary credits weapon fire to Rift Apart; the Game Informer read credits it to Gundam Battle Operation 2 and gives bolt pickups for Rift Apart [88].
8. **Hogwarts light bar.** Official post says it changes with spells and damage [9]; PC players report no change [65] (platform difference, not a contradiction).
9. **Flash area thresholds.** WCAG's area rule differs from XAG's roughly 20 percent and GAG's 25 percent [26] [27] [29].
10. **Light bar and speaker in Alien: Isolation.** Light bar confirmed by the developer [52]; speaker use is claimed by one outlet only [snippet].

### 6.2 Could not verify

- **Sony developer documentation** (TRC, API guidance) for the light bar or speaker: not public.
- **Mark Cerny** first-hand statements: Wired blocked; nothing retrieved.
- **GDC 2025 Astro Bot session**: existence, title, speaker confirmed [24]; date, length, video and slides availability, and content beyond the abstract not verified.
- **Speaker driver size and frequency response** for DualSense and DS4: no teardown or measurement found.
- **The Last of Us audio recorders and flashlight click**; **Fallout 4/76 Pip-Boy and holotapes**; **RDR2, Call of Duty, Destiny 2 speaker use**; **Alan Wake 2 speaker**; **Horizon** speaker and light bar: nothing retrievable or confirmed.
- **Light bar in** Horizon, Ghost of Tsushima, Spider-Man, Returnal, Deathloop, Cyberpunk, Destiny 2, Fortnite, Rocket League, Fallout, Borderlands, Outer Worlds 1 and 2: nothing confirmed. Avowed: "some lightbar support" only.
- **Resident Evil Village** health colour: one article via a search summary; the page as read did not show it. RE3: search summaries only.
- **Primary Rockstar page for GTA VI settings**: timed out; all setting names come from guide sites.
- **Spider-Man controller speaker modes** (Functional, Off, volume): Insomniac, Nixxes and GameSpot pages returned 403; the details are from a search summary.
- **Deathloop speaker option and missing-voice complaint**: Gamepur returned 403; from a search summary.
- **First-pass claims not re-verified here**: EA FC 26 whistle latency, Battlefield 6 "Weak" not reducing resistance, Rift Apart on PC via Steam Input, LevelUp's battery claim, STALKER 2 radio. Digital Trends' "more annoying than useful" is now confirmed [36]. Kotaku's Call of Duty fatigue piece is now confirmed [103].
- **Family Gaming Database**, **Can I Play That**, **AbleGamers**: first-hand pages not retrieved.
- **How PS5 system trigger and vibration settings behave on a PC mod**: no source.
- **Whether a headphone connection can be detected from a PC mod**: no source.
- **Pages that failed**: web.archive.org (blocked by the tool), Destructoid, Videogamer, GameSpot (three articles), Twinfinite, Insomniac and Nixxes support, EA forum, EA Able, Gamepur, PSU Alan Wake 2, Wired, psdevwiki, Empire (paywall), Tom's Guide pages (body missing), several GamesRadar pages (truncated), Sony light bar support page (404), Sony's 2020 hands-on post (404).

---

## 7. Sources

Type: P primary, S secondary, C community, G guideline or standard. A dagger marks a page that carried little relevant text.

1. https://www.playstation.com/en-us/support/hardware/adjust-general-controller-settings/ | P | undated | PS5 controller settings and their names; no level names.
2. https://www.playstation.com/en-us/support/hardware/ps5-change-audio-output/ | P | undated | Headphones and Controller Speakers volume; mute button.
3. https://blog.playstation.com/2020/04/07/introducing-dualsense-the-new-wireless-game-controller-for-playstation-5/ | P | 2020-04-07 | Light bar relocation; haptics; triggers; design intent.
4. https://www.playstation.com/en-us/accessibility/ | P | undated | Customisable vibration and trigger intensity; assist mode disables haptics and triggers.
5. https://blog.playstation.com/2021/05/13/devs-reveal-their-upcoming-dualsense-wireless-controller-implementations/ | P | 2021-05-13 | Ghostwire and Gundam speaker; Subnautica and Life is Strange light bar.
6. https://blog.playstation.com/2021/05/13/how-housemarque-created-returnals-immersive-dualsense-controller-effects/ | P | 2021-05-13 | Haptic pillars; restraint.
7. https://blog.playstation.com/?p=348960 | P | 2021-05-11 | Returnal scan sounds on the speaker; accessibility in settings.
8. https://blog.playstation.com/2020/11/23/immerse-yourself-in-deathloop-on-ps5-with-the-dualsense-controller/ | P | 2020-11-23 | Deathloop speaker and radio; jam; empty trigger.
9. https://blog.playstation.com/2022/05/24/how-hogwarts-legacy-taps-ps5-features-to-make-gameplay-feel-magical/ | P | 2022-05-24 | Speaker without headphones; house-colour light bar with flashes.
10. https://blog.playstation.com/?p=377367 | P | 2023-03-22 | RE4 radio on speaker; light bar in the dark.
11. https://blog.playstation.com/?p=374622 | P | 2023-01-25 | Dead Space RIG cues on the speaker.
12. https://blog.playstation.com/2022/08/26/the-last-of-us-part-i-full-list-of-accessibility-features/ | P | 2022-08-26 | Dialogue haptics; per-category vibration sliders.
13. https://blog.playstation.com/?p=378592 | P | 2023-04-27 | Jedi: Survivor light bar matches lightsaber.
14. https://blog.playstation.com/2021/10/25/the-tactile-experience-of-playing-call-of-duty-vanguard-on-ps5/ | P | 2021-10-25 | Live trigger toggle; break-point feedback.
15. https://blog.playstation.com/2026/11/10/pre-load-grand-theft-auto-vi-on-ps5-starting-today/ | P | 2026-11-10 | GTA VI uses speaker, haptics, triggers; adjustable via accessibility.
16. https://blog.playstation.com/2024/09/09/astro-bot-how-team-asobi-created-a-unified-vision-for-fun/ | P | 2024-09-09 | Aoki on design philosophy. (†)
17. https://blog.playstation.com/2013/02/20/dualshock-4-revealed-pushing-the-boundaries-of-play/ | P | 2013-02-20 | DS4 light bar and speaker purpose.
18. https://blog.playstation.com/2013/04/25/dualshock-4-developers-speak/ | P | 2013-04-25 | Developers video post; no transcript. (†)
19. https://blog.playstation.com/2013/10/03/transistor-and-the-secrets-of-the-dualshock-4/ | P | 2013-10-03 | Transistor light bar; speaker "looking into that".
20. https://blog.playstation.com/?p=384830 | P | 2023-09-28 | Spider-Man 2 accessibility; no controller speaker detail. (†)
21. https://blog.playstation.com/?p=376588 | P | 2023-02-27 | Outer Worlds Spacer's Choice trigger effects by weapon.
22. https://www.playstation.com/en-us/editorial/how-death-stranding-directors-cut-expands-kojimas-sci-fi-epic/ | P | 2021 | Trigger resistance adjustable; option to play without it.
23. https://www.playstation.com/en-us/games/the-outer-worlds-2/ | P | undated | TOW2 vibration, trigger off options.
24. https://gdcvault.com/play/1035347/Feel-the-World-The-DualSense | P | GDC 2025 | Session title, speaker, abstract.
25. https://manuals.playstation.net/document/en/ps4/settings/controller.html | P | undated | PS4 light bar brightness and speaker volume.
26. https://www.w3.org/WAI/WCAG22/Understanding/three-flashes-or-below-threshold.html | G | undated | Three flashes or below-threshold rule.
27. https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/118 | G | updated 2026-12-02 | XAG 118 photosensitivity.
28. https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/110 | G | updated 2026-12-02 | XAG 110 haptics off and strength; redundant channels.
29. https://gameaccessibilityguidelines.com/avoid-flickering-images-and-repetitive-patterns/ | G | undated | Flicker failure criteria.
30. https://gameaccessibilityguidelines.com/include-toggle-slider-for-any-haptics/ | G | undated | Haptics toggle and slider.
31. https://igda-gasig.org/?p=1308 | G | undated | Vibration at system level.
32. https://androidcentral.com/how-adjust-brightness-your-ps5-dualsense-controller | S | 2020-11-10 | DualSense brightness: Bright, Medium, Dim; no off.
33. https://www.techradar.com/how-to/how-to-turn-off-ps5-adaptive-triggers-and-haptic-feedback | S | 2023-03-30 | Weak, Medium, Strong, Off for triggers and vibration.
34. https://www.powerpyx.com/ps5-how-to-turn-off-r2l2-trigger-intensity/ | S | 2020-11-07 | Four levels; mic forces Weak.
35. https://www.digitaltrends.com/gaming/how-to-turn-off-ps5-triggers/ | S | 2024-05-12 | Strong, Medium, Off.
36. https://www.digitaltrends.com/gaming/how-to-turn-off-ps5-controller-speaker/ | S | 2024-10-23 | Speaker "more annoying than useful"; toggle path.
37. https://www.digitaltrends.com/?p=2788483 | S | 2021-09-23 | Death Stranding DC speaker (BB) and haptics.
38. https://gameranx.com/updates/id/25016/article/grand-theft-auto-5-will-make-use-of-ps4-only-features/ | S | 2014-11-05 | GTA V PS4 speaker radio, phone; light bar red and blue.
39. https://www.pushsquare.com/news/2014/11/what_will_the_dualshock_4s_light_bar_do_in_grand_theft_auto_v_ps4 | S | 2014-11-05 | GTA V PS4 light bar blue and red; radio and phone.
40. https://www.slashgear.com/1656315/ps4-controller-lights-meaning-explained | S | 2024-09-09 | PS4 light colours; GTA V red and white; God of War, Witcher.
41. https://www.videogameschronicle.com/news/full-patch-notes-cyberpunk-2077s-next-gen-1-5-update/ | S | 2022-02-15 | Cyberpunk 1.5: speaker for holocalls, texts, V's head.
42. https://www.engadget.com/the-last-of-us-part-i-accessibility-options-ps5-dualsense-haptic-feedback-dialogue-184250734.html | S | 2022-08-26 | Dialogue haptics, Gallant quote.
43. https://www.pushsquare.com/features/how-accessibility-options-help-disabled-gamers-beat-the-last-of-us-part-i | S | 2022-09-26 | Disabled testers on dialogue haptics, Ledge Guard.
44. https://www.gematsu.com/2024/03/ps5-system-software-update-now-available-adds-dualsense-controller-sound-enhancements-and-share-screen-interactions | S | 2024-03-13 | Louder, clearer controller speaker; Control Center volume.
45. https://digitaltrends.com/gaming/resident-evil-4-dualsense-controller | S | 2023-03-25 | RE4 codec calls processed like radio; weapon sounds; trigger comment.
46. https://gamerant.com/dead-space-remake-dualsense-controller/ | S | 2023-01-26 | Dead Space speaker cues; Motive night-play warning.
47. https://techradar.com/features/buy-the-dead-space-remake-if-you-want-to-see-what-the-ps5-controller-can-do | S | 2023-02-02 | Flatline heart monitor on speaker.
48. https://ggrecon.com/guides/dead-space-remake-dualsense-features | S | 2023-01-26 | Dead Space trigger intensity path.
49. https://gameranx.com/updates/id/329308/article/stray-makes-controller-purr-when-the-cat-is-sleeping/ | S | 2022-07-12 | Stray speaker and haptic cat.
50. https://www.kitguru.net/desktop-pc/mustafa-mahmoud/kitguru-games-why-got-hits-different-sounds-sensations-and-subtleties/ | S | 2024-05-20 | Tsushima sounds on the speaker, haptics added on PS5.
51. https://www.videogameschronicle.com/news/ps5-controllers-haptic-feedback-will-be-a-big-deal-says-sucker-punch-founder | S | 2020-07-21 | Sucker Punch on wind through the speaker.
52. https://shacknews.com/article/83743/dualshock-turns-into-motion-tracker-in-ps4-version-of-alien | S | 2014-03-27 | Alien: Isolation light bar sync, Hope's statement.
53. https://shacknews.com/article/79048/how-dualshock-4s-light-bar-works-in-killzone-shadow-fall | S | 2013-05-03 | Killzone health colour.
54. https://www.pushsquare.com/news/2013/05/what_does_the_ps4_controllers_light_bar_do_in_killzone_shadow_fall | S | 2013-05-04 | Killzone health, Yoshida to Edge.
55. https://shacknews.com/article/81442/how-transistor-uses-the-playstation-4-light-bar-to-form | S | 2013-10-04 | Transistor light bar details.
56. https://www.pushsquare.com/news/2014/04/guide_how_to_dim_the_ps4_controllers_light_bar | S | 2014-04-30 | PS4 dim options.
57. https://digitaltrends.com/gaming/major-ps4-update-brings-fancier-videos-dimmer-controller | S | 2014-04-30 | v1.70, glare rationale.
58. https://kotaku.com/dim-the-lights-on-that-dualshock-4-baby-and-lets-set-1548703343 | S | 2014-03-21 | Light bar will be dimmable, not off.
59. https://gamedeveloper.com/design/sony-built-that-light-bar-into-the-dualshock-4-for-vr-tracking | S | 2014-05-08 | Light bar for tracking; must stay on.
60. https://www.pushsquare.com/news/2013/07/worry_not_developers_can_switch_off_the_dualshock_4s_light_bar | S | 2013-07-09 | Developers can switch it off in-game.
61. https://gameranx.com/updates/id/15912/article/dualshock-4-lightbar-can-t-be-disabled-may-reflect-off-your-tv | S | 2013-07-08 | Can't be disabled; TV reflections.
62. https://androidcentral.com/fun-and-clever-ways-hide-your-dualshock-4-controller-lightbar | S | 2017-06-14 | Why players cover it.
63. https://charlieintel.com/ps4-controller-light-bars-color-matches-your-players-squad-color-in-game/47805/ | S | 2018 (updated 2020-12-09) | Black Ops 4 squad colour.
64. https://pushsquare.com/news/2019/09/death_strandings_baby_can_communicate_with_you_through_your_ps4_controller | S | 2019-09-27 | Kojima: BB via DS4 speaker, optional.
65. https://steamcommunity.com/app/990080/discussions/0/3824162683815325574 | C | 2023-05 to 2023-08 | Hogwarts PC: no speaker, light not changing.
66. https://steamcommunity.com/app/1817070/discussions/2/4859966604397370054 | C | 2022-08-16 | Spider-Man Remastered speaker too quiet.
67. https://steamcommunity.com/app/2909400/discussions/0/597391023313805094 | C | 2025-01-26 | FF7 Rebirth voice lines too quiet; Returnal fine.
68. https://steamcommunity.com/app/1895880/discussions/0/3801652295714569211 | C | 2023-07 to 2024-12 | Rift Apart PC speaker reports and sounds list.
69. https://steamcommunity.com/app/1850570/discussions/0/592896329446852360/ | C | 2025-05 to 2025-07 | Death Stranding BB speaker option and PC workaround.
70. https://www.gog.com/forum/cyberpunk_2077/21_dualsense_speaker | C | 2023-12-09 | Cyberpunk PC speaker silent then quiet.
71. https://www.corsair.com/us/en/explorer/gamer/accessories/how-to-stop-ps5-controller-acting-as-a-speaker-on-pc/ | S | undated | PC default output hijack.
72. https://playfront.de/en/?p=85006 | S | 2013-05-06 | DS4 speaker skepticism; no specs.
73. https://sensepost.com/blog/2020/dualsense-reverse-engineering/ | C | 2020-11-23 | USB speaker, stereo mode claim.
74. https://www.laptopmag.com/news/ps5-dualsense-controller-offers-a-new-level-of-immersion-heres-a-look-inside | S | 2020-11-03 | Teardown; no speaker spec.
75. https://www.ifixit.com/Guide/Sony+DualSense+Controller+Speaker+Replacement/142064 | S | undated | Speaker part; no dimensions.
76. https://app.unpkg.com/dualsense-ts@6.15.0/files/dist/audio.d.ts | C | undated | USB audio class; USB-only claim.
77. https://cdn.jsdelivr.net/npm/dualsense-ts@6.15.0/dist/hid/dsp.d.ts | C | undated | Codec and amp names (unofficial).
78. https://github.com/Jellybit/DualSense-Haptic-Designer | C | undated | 4-channel USB audio; mono speaker on channel 2.
79. https://www.gamedeveloper.com/game-platforms/the-ps5-dualsense-gamepad-doubles-down-on-dream-of-next-gen-immersion | S | 2020-04-07 | DualSense reveal coverage; no speaker.
80. https://www.cgmagonline.com/interviews/the-team-behind-the-astros-playroom | S | 2020-12-22 | Doucet on haptic pacing and priorities.
81. https://techradar.com/gaming/consoles-pc/team-asobi-says-astro-bot-will-push-the-dualsense-controller-to-a-new-level | S | 2024-06-13 | Doucet on trigger design.
82. https://www.gamedeveloper.com/design/-it-s-okay-to-make-a-small-game-astro-bot-director-nicolas-doucet-says-tiny-ideas-contain-huge-potential | S | 2025-03-21 | GDC 2025 Doucet talk.
83. https://www.psu.com/news/ps5-dualsense-haptic-feedback-and-adaptive-triggers-can-be-disabled/ | S | 2020-10-30 | Sony: reduce or disable haptics and triggers.
84. https://www.svg.com/270780/the-crucial-reason-you-can-turn-off-this-ps5-controller-feature | S | 2020-10-30 | AbleGamers Haynes warning.
85. https://gamertweak.com/ps5-dualsense-sound-effects | S | 2020-11-02 | Speaker captured in Astro's Playroom. (†)
86. https://www.psu.com/news/returnal-dev-says-dualsense-haptic-feedback-offers-new-layer-of-fidelity-and-expression-possibilities/ | S | 2021-03-01 | Returnal haptics; no speaker. (†)
87. https://androidcentral.com/does-dualsense-change-game-control-ps5-not-really | S | 2021-02-02 | Control's limited DualSense use.
88. https://www.gameinformer.com/2021/05/13/ps5-game-developers-reveal-upcoming-dualsense-features | S | 2021-05-13 | Rift Apart bolts on speaker; True Colors light bar.
89. https://shacknews.com/article/137120/spider-man-2-dualsense-features | S | 2023-09-19 | SM2 haptics; no speaker detail. (†)
90. https://gematsu.com/2023/09/marvels-spider-man-2-details-accessibility-features | S | 2023-09-28 | SM2 accessibility; no speaker detail. (†)
91. https://www.rpgsite.net/feature/19647-avoweds-anniversary-update-is-a-great-excuse-to-return-to-eora-but-the-ps5-version-should-have-been-better | S | 2026-02-17 | Avowed PS5: light bar support, no extra haptics.
92. https://www.techradar.com/gaming/avowed-ps5-review | S | 2026-03-06 | Avowed PS5: praise for triggers and haptics.
93. https://mp1st.com/news/avowed-anniversary-update-ps5-day-one-patch-2-000-001 | S | 2026-02-17 | Vibration intensity max 1.0 to 2.0.
94. https://www.player.one/gta-6s-dualsense-features-could-change-how-gunfights-feel-164468 | S | 2026-11-16 | GTA VI Sony claims versus speculation.
95. https://www.pcguide.com/news/gta-6-is-draining-your-ps5-controller-battery-twice-as-fast-as-other-games-tests-show-but-you-can-fix-it/ | S | 2026-11-30 | GTA VI battery claim and speaker-off fix.
96. https://culturedvultures.com/gta-6-how-to-turn-off-the-ps5-controller-speaker/ | S | 2026-11-30 | GTA VI speaker and scanner toggles; volume via system.
97. https://allthings.how/gta-6-accessibility-options/ | S | 2026-11-19 | GTA VI controller options and defaults.
98. https://retrobroker.com/en-US/us/blog/best-ps5-dualsense-settings-gta-6 | S | undated | GTA VI DualSense options (affiliate site).
99. https://runonconsole.com/guides/how-to-set-up-and-customize-dualsense-settings-for-gta-6/ | S | 2026-12-01 | GTA VI guide with conflicting menu names.
100. https://gta6map.net/wiki/gta-6/guides/gta-6-audio-settings | C | undated | GTA VI speaker contents; unavailable with headphones.
101. https://bgr.com/2191746/what-playstation-5-controller-colors-mean | S | 2026-06-15 | Light bar colours; no per-player colour list.
102. https://www.pushsquare.com/news/2020/10/ps5s_controller_features_led_lights_to_denote_which_player_you_are | S | 2020-10-04 | Four player LEDs.
103. https://kotaku.com/my-hands-don-t-like-ps5-call-of-duty-s-adaptive-trigger-1845670412 | S | 2020-11-13 | Trigger fatigue; turned off.
104. https://newsroom.activisionblizzard.com/p/how-controllers-evolved-to-serve | P | 2023-06-23 | Turning off trigger haptics helps disabled players.
105. https://www.psu.com/news/destiny-2-update-2-27-adds-native-dualsense-pc-support-changes-to-abilities-activities-amor-and-more/ | S | 2021-08-25 | Destiny 2 native DualSense on PC; no detail. (†)
106. https://www.playstation.com/en-us/accessories/dualsense-wireless-controller/ | P | undated | Product page: no speaker mention; light bar "reimagined"; PC may need USB.

**Search-result-only pages (not counted; claims marked [snippet])**: Gamepur Deathloop speaker, Insomniac and Nixxes Spider-Man accessibility pages, GameSpot Miles Morales accessibility, Twinfinite Spider-Man 2, Tom's Guide Horizon, GamesRadar DS4 speaker and light bar roundup, GamesRadar RE3 light bar, WeGotThisCovered RE3, Trusted Reviews and T3 Killzone, GamesBeat and Stevivor Astro's Playroom, Videogamer GTA V, Destructoid BB, Empire Ghost of Tsushima, Steam Cyberpunk threads, EA forum Jedi: Survivor, X post on GTA VI light bar, schedule.gdconf.com, GameSpot DualSense teardown, Sony R&D (Konishi).
