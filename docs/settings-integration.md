# Settings inside the game's own menu

The mod is meant to serve many games: one DLL that knows only the controller, and a game pack per game (today the Lua mod) that knows the game. This page has two parts. The first is the pattern every game repeats: what the DLL already offers any game, and the three levels of investigation each new game needs. The second is that investigation for The Outer Worlds 2: how its settings menu is built, why its PS5 controller rows (adaptive triggers, light bar) do not show on PC, and what its game pack does about them. Every claim is either a **source** (a header line, the object dump, or an extracted asset value) or an **inference**, and the two are kept apart.

Paths: "H" is the UE4SS SDK header dump in `.recon/sdk/` (`Arkansas.hpp` unless another file is named). "D" is the live object dump of a gameplay session, `.recon/run5/UE4SS_ObjectDump.txt`; line numbers are `grep -an` lines. "A" is the game's assets as extracted by T30, reported in `docs/coverage.md` §5.1 to 5.3 on branch `ow2ds/T30-coverage`. T31 did not extract the assets again, so its A values are second-hand. T36 read the same extracts first-hand (T30's `t30b` folder on the PC: `CombinedSettingsList`, `Settings_1`, `SettingsMenu_BP` and every OEI asset under `SettingsMenu/Subsystem/`); those lines are marked "A (T36)". "X" is the game executable, `TheOuterWorlds2-Win64-Shipping.exe` (182,813,848 bytes, 2026-12-07), read with Capstone from a scratch copy: addresses are virtual addresses in that build, and change with every patch.

## Part 1: the pattern for every game

### What the DLL offers any game

None of this names a game:

- **The `[game]` settings.** `game.rumble`, `game.adaptive_triggers` and `game.lightbar` are the running game's own controller toggles as its pack reports them with `set game.<x> yes|no`. They are never saved, and either side being off turns the feature off (design guide rule O6). Every game with a vibration switch, and every console port with trigger or light bar switches, maps onto these three.
- **Settings a game pack defines.** A pack adds rows of its own with `define` (`docs/architecture.md`, "Settings a game pack defines"). They appear in `ow2ds_tool config menu` beside the DLL's, are checked against their range and saved in their own section of `ow2ds.ini`. Handing a changed value back to the pack is designed, not built.
- **One menu for every game.** `ow2ds_tool config menu` builds itself from the DLL's `describe` answer, so it needs no change per game or per setting.

### The three levels, per game

| Level | Question | What generalises | What is per game |
|---|---|---|---|
| A. Follow the game's toggles | Where does the game keep its vibration, trigger and light bar switches, and can they be read safely? | The `set game.*` lines; the rule of not trusting a value the game may have written for a feature it disables on PC (follow only a change; see Part 2, "The rule"). | The class and members, the reading code with its breadcrumbs, and whether the stored default can be trusted. |
| B. Reveal console-only rows | Does the PC build carry the console's rows, and what hides them? | The method: find how a row is defined, list every reflected visibility switch, capture the runtime row list with the menu open, and change nothing unless a specific, reflected and reversible switch exists. | The menu's data model, the assets, the probe walk. |
| C. Our rows in the game's menu | Can the mod's settings live in the game's own menu? | The method: look first for the game's own data-driven settings (in this game, OEI setting assets with gameplay tags), which a pak can add rows to and the pack can read without writes; then a native hook, an injected widget, or the external menu plus pack-defined rows. The external menu is the fallback. | The settings framework, its assets and tags, how paks load, and the crash history of that game. |

A new game's pack starts with Level A only if the toggles are reflected, plain values, and does Level B as a read-only capture first, as below.

## Part 2: The Outer Worlds 2

### Short answer

- The two rows exist in the game's data, and both assets list them for every platform (A, re-read first-hand in T36). Nothing reflected hides them and the menu's Blueprint has no platform logic, so native code hides them (inference; T36 narrowed where, but did not find the function: S8).
- The game's toggle values can be read safely: they are three plain bool members of the settings object. The mod can follow them (Level A, built, **off by default**: `game_settings = false` in `config.lua`).
- No safe, reflected and reversible way to reveal the rows exists (Level B: no). A read-only probe capture shows whether they reach the menu's runtime list.
- Our own rows **can** go into the game's menu through the game's own data path, the OEI settings (S9): a pak of new OEI setting assets plus an edited row list and settings collection. The game then draws the rows, saves their values in its own ini, and the Lua mod reads the values and sends them to the DLL. This is the recommendation (Level C, route C1'). The Lua half is built and tested, off and unwired. A one-row pak ("Adaptive Triggers") is built by script on the Mac and checked offline, not installed; releasing it needs a player-side build, which needs an Oodle decision (see "The one-row pak").

### Sources

#### S1. Where the toggles are stored

- `UIndianaGameUserSettings : UGameUserSettings` (H :25134). Members:
  - `bool bControllerAdaptiveTriggersEnabled` at 0x268 (:25147);
  - `bool bControllerLightBarEnabled` at 0x280 (:25148);
  - `bool bControllerRumbleEnabled` at 0x330 (:25156).
- Setters: `SetControllerRumbleEnabled` (:25366), `SetControllerLightBarEnabled` (:25369), `SetControllerAdaptiveTriggersEnabled` (:25374). Getters: `GetController...Enabled` (:25482 to :25490).
- D 59988, 59989, 59997: the three `BoolProperty` members at those offsets.
- D 176160: one live object, `/Engine/Transient.IndianaGameUserSettings_2147482548`. It is owned by the engine, not by a level.
- The game has no member for rumble strength, trigger strength or light bar brightness (H: the class has no other Rumble, Vibration, Haptic or Intensity member).
- `GameUserSettings.ini` keys: `bControllerAdaptiveTriggersEnabled`, `bControllerLightBarEnabled`, `bControllerRumbleEnabled` (`docs/game-recon.md`). The ticket records that the PC ini stores the two PS5 toggles as `False`.

#### S2. How a menu row is defined

- `ESetting` (H `Arkansas_enums.hpp` :5490 to :5717) has `ControllerRumble = 110` (:5601), `EnableAdaptiveTriggers = 209` (:5700) and `EnableLightbar = 210` (:5701). D 117674, 117773 and 117774 confirm the values.
  - 209 and 210 come after `HardwareRayTracing = 208`, so they were probably added late (inference from the enum order in H).
- `UOwSettingsList : UDataAsset` (:31758) has `TArray<FCombinedSettingCategory> CombinedSettingsList`. Each level contains the next:
  - `FCombinedSettingCategory` (:2049): `SettingCategory`, `SubcategoryGroups`.
  - `FCombinedSettingGroup` (:2056): `bUseSubcategoryEnum`, `SubcategoryEnum`, `OverrideSubcategoryDefinition`, `SettingItemsInGroup`.
  - `FSettingItemToBuild` (:6555): `SettingToBuild`, `DependentSettings`.
  - `FSettingToBuild` (:6576): `SettingType` (`ECombinedSettingType`: Default 0, SubsystemAsset 1, SpecialButton 2; `Arkansas_enums.hpp` :1210), `UserSettingToBuild` (an `ESetting`), `SettingAssetToBuild` (a `UOEIUserSetting*`).
  - D 140349 to 140381 confirm every field name.
- A row is therefore one of two kinds: a legacy `ESetting` id, which is how 110, 209 and 210 appear, or an OEI setting asset.
- D 176554: the menu's list asset is `/Game/UI/Menus/SettingsMenu/CombinedSettingsList.CombinedSettingsList`.
- `USettingsMenuData` (:35904): `TMap<ESetting, FSettingDescription> SettingMap`. `FSettingDescription` (:6546) holds the name, the description, the subcategory and `TMap<EPlatformFamily, FSettingPlatformStringContainer> PlatformOverrides`. These are per-platform strings only, with no visibility flag.

#### S3. Every platform or visibility switch the headers have

- `UOEIUserSetting.PlatformRestriction` (H `OEISettings.hpp` :106; `EOEISettingPlatformRestriction`: None, WindowsOnly, ConsoleOnly). This applies only to OEI setting assets.
- `UOwSettingsSubsystem.HiddenTags`, a `TArray<FGameplayTag>` at 0x218 (:31784; D 66896). OEI assets carry a `SettingTag`; `ESetting` rows do not.
- `FDependentSettingsToBuild` (:2948): a row shown or locked by another row's value. This is not a platform rule.
- `USettingsMenuWidget` (:36022) has:
  - `UserSettings` (0x930) and `DisplayUserSettings` (0x940; :36090; D 71691);
  - `RuntimeCombinedSettingsList`, a `UOwSettingsList*` at 0xDF0 (:36111; D 71724);
  - `LockedSettings` and `ModifierSettings`, both string arrays.
- Its reflected functions are `ValueChanged`, `OnParentSettingChanged`, `OnPendingSettingChanged` and the quality setters. There is no reflected function such as IsSettingVisible, ShouldShow or IsConsole on any settings class (D, by function name).
- `UUserSetting`, `UUserSettingBool`, `UUserSettingFloat` and `UUserSettingInt32` (:39065 to :39099) have no members beyond their control widget.

#### S4. What the assets say (A, from the coverage survey, `docs/coverage.md` §5.3; not re-extracted here)

- `CombinedSettingsList` → Control → the controller group lists, in order:
  1. `InvertControllerX`
  2. `InvertControllerY`
  3. `AutoSprint`
  4. `ControllerSensitivity`
  5. a separator
  6. `ControllerADSSensitivity`
  7. `ControllerDeadZoneLeftInner`
  8. `ControllerRumble`
  9. `EnableAdaptiveTriggers`
  10. `EnableLightbar`
- `EnableAdaptiveTriggers` and `EnableLightbar` have no `PlatformOverrides`, and their list entries have no platform condition. String ids: adaptive triggers 6564 and 6565, light bar 6566 and 6567.

#### S5. What runs on PC (D)

- The PS5 feature subsystems appear only as class default objects:
  - `Default__D11LightBarSubsystem` (D 156740);
  - `Default__AdaptiveTriggerSubsystem` (162599);
  - `Default__ArkansasAdaptiveTriggerSubsystem` (162602);
  - `Default__ArkansasLightBarSubsystem` (162605).
- The dump has no live instance of any of the four classes, although it was taken during gameplay.
- The settings subsystem is live: `SettingsSubsystem_C_2147482472` under the game instance (D 176653).

#### S6. Other controller switches the survey found (`docs/coverage.md` §5.1)

- `UArkansasLightBarSubsystem.SetLightBarEnabled(bool)` and the console variable `D11.AdaptiveTriggers.StrengthScalar` exist, but neither is a settings-menu item. Both belong to the subsystems that have no live instance on PC (S5), so neither is used here.
- `TriggerLayout` and `BumperLayout` (`UI/Menus/SettingsMenu/Subsystem/Control/`) decide which trigger does what. The mod assumes the default layout. Following them is not part of this work.

#### S7. The assets, read first-hand (A (T36))

- `CombinedSettingsList`: the controller group holds `ESetting::EnableAdaptiveTriggers` and `ESetting::EnableLightbar` as `SettingType` `Default`, no asset, no `SpecialButton`, `DependentSettings` empty: the same shape as `ControllerRumble`. 34 entries elsewhere in the list are `SubsystemAsset` rows (S9).
- `Settings_1` (`USettingsMenuData`): `SettingMap` has 216 entries, including both rows, with names and descriptions (6564 to 6567), subcategory `ControlsController` and `PlatformOverrides` empty. A missing description cannot be what drops them.
- `SettingsMenu_BP`: its only visibility values are `ESlateVisibility` on its own panels; no name with Platform, Adaptive, Lightbar, Console, PS5, DualSense or Filter. The row build is native (`USettingsMenuWidget`).
- `UseXboxSaves` is the one OEI asset with `PlatformRestriction` set (`WindowsOnly`), so the OEI path does filter by platform; the `ESetting` path has no such field.

- Runtime (T38, `ow2ds_probe_4.txt`, auto probe at 12:56:58 on 2026-12-12, read on the PC, not committed): the live asset list holds 110, 209 and 210 as legacy rows, last in category 3, subcategory 4; the live `SettingsSubsystem_C` points at that same asset object; its six `HiddenTags` (HUDScaling, GlobalScaleHUD, Difficulty, Sorting, BumperLayout, TriggerLayout) cannot touch legacy rows. Still open: whether the open menu's `RuntimeCombinedSettingsList` keeps them (the menu was closed for that run, and the F8 run with it open hung before writing).

#### S8. The executable (X)

- The UFunction thunks for the six toggle functions exist in the PC build; each getter and setter is a one-line inline read or write of the S1 members (`GetControllerAdaptiveTriggersEnabled` at 0x146a71918 reads `[this+0x268]`; the setter thunk at 0x146a72ebc writes it and broadcasts the delegate at `+0x270`). The settings object itself is complete on PC.
- No jump table in X that a byte scan finds switches over `ESetting` with cases for 209 or 210 (every `cmp`/`ja` table with a bound from 64 to 255, with its index offset; the two that cover 209 and 210 switch over HRESULT codes). No code compares a value with both 209 and 210, or tests the range 209 to 210 (byte scans of `cmp` and `lea`/`add` forms).
- 0x146db97cc is a native table that pairs `ESetting` values with getter delegates; it registers 1, 16, 17, 18, 23, 30, 31, 110, 211, 218 and 251, not 209 or 210. Its object is probably the menu widget (writes at `+0xc88` and `+0xca8`, inside `USettingsMenuWidget`'s unreflected range); it is a change-listener table, not the row builder, so this is suggestive only.
- Inference: whatever drops the rows is not a test on their values. The likeliest shapes are code compiled only for PS5 (a `#if` around their row factory, so the PC build has nothing that can build them) or a test on the PS5 subsystems' existence (S5). Naming the function needs a decompiler (Ghidra or IDA); not attempted.

#### S9. The OEI settings: the game's data-driven rows (H `OEISettings.hpp`, A (T36), the PC's ini)

- A row of type `SubsystemAsset` points at a `UOEIUserSetting` asset: `UOEIBooleanSetting` (default, on/off strings), `UOEIFloatSetting` (default, min, max, step, numerical type), or `UOEIIntegerSetting` (also options or colours). Each carries `DisplayName`, `Description` (`FLocString`: string table id and string id, or a `StringTableName`), `PlatformRestriction` and a `SettingTag` (`FGameplayTag`). Example: `Subsystem/Control/LookPitchMultiplier`, tag `OEIUserSetting.Controls.LookPitchMultiplier`.
- `UOEISettingsSubsystem` (`SettingsSubsystem_C` derives from it through `UOwSettingsSubsystem`) registers every asset in its `DefaultSettingsCollection` (`Subsystem/DefaultSettings`, a list of the assets) into `RuntimeBoolSettings`, `RuntimeIntSettings` and `RuntimeFloatSettings`, maps from tag to value. It has reflected `GetSetting{Bool,Int,Float}Value(tag)` and `BindSetting...Value_Dynamic` change callbacks.
- The class's config is `GameUserSettings`: the PC's `GameUserSettings.ini` holds all three maps under `[/Game/UI/Menus/SettingsMenu/Subsystem/SettingsSubsystem.SettingsSubsystem_C]`, keyed by tag name. The game saves these rows' values itself.
- Tags: 63 `OEIUserSetting.*` names are strings in X (native tags). Others the ini uses, such as `OEIUserSetting.HUDScaling.Ammo`, are not in X, so they come from data. The legacy `pakchunk0-Windows.pak` names `DefaultGameplayTags.ini` and `ARX1GameplayTags.ini` in its index (a string search of the file; their contents are compressed and not read). Inference: the game registers tags from ini files in its paks, so a mod pak can most likely add its own the same way.
- Loading extra paks: the `Paks` folder has no `.sig` files (no pak signing), and UE4SS's BPModLoader is installed with an empty `Paks/LogicMods`. Inference, not tested: the game mounts an extra IoStore container (`.pak`, `.utoc`, `.ucas`) placed under `Paks`, as UE 5.4 does by default.

### Inferences

1. **The rows are hidden by native code, not by data.** The PC asset lists both rows with no platform condition (S4, S7), their descriptions are complete, and the menu Blueprint has no platform logic (S7). The only reflected switches (`PlatformRestriction`, `HiddenTags`) apply to OEI assets, not to `ESetting` rows (S3). What remains is native C++ in the menu build. A likely candidate is a check on whether the feature's subsystem exists: on PC, none of the four is ever created (S5), or row code built only for PS5. T36 found no test on the two values in X (S8); the function is not identified.
2. **T30's "so they appear on PC" conflicts with the ticket's report that the rows do not show.** The asset alone cannot settle this. The Level B capture can: it shows whether 209 and 210 are in the asset list, whether they are in the open menu's `RuntimeCombinedSettingsList`, and how many rows the menu built (`DisplayUserSettings`).
3. **Why the ini says False.** If the feature is unavailable, its native default is probably false, and the game writes back what it holds. It follows that, on PC, a `False` read at start says nothing about what the player wants.
4. **Rumble is different.** `ControllerRumble` has per-platform strings, so its row is in use on PC (A), and its default is probably true. That is not checked: the ini line for rumble was not seen.

### Where this page and the coverage survey differ

The coverage survey (T30, `docs/coverage.md` §5) and this page (T31) were written the same night from the same header dump and object dump. Only the survey extracted the assets. Every statement under Sources marked A is the survey's. The S-lines marked H or D, the inferences, and everything from Level A on are this page's own. Where the two differ:

| Point | Survey (`docs/coverage.md`) | This page | Which stands |
|---|---|---|---|
| Whether the adaptive-trigger and light-bar rows show on PC | §5.3: "they appear on PC", from the list entry having no platform condition; §6 gap 2 repeats it. Its own §7 lists the visibility as unconfirmed. | The ticket reports the rows do not show. The asset alone cannot settle it, and native code may hide them (Inference 1). | Open. The survey's data fact (no platform condition in the asset) stands. "They appear" is unconfirmed until the Level B capture or a screenshot of Options > Controls. |
| Whether the mod reads the game's three toggles | §5.1 column "Used by the mod: no"; §5.3 "the game's own off switches do nothing to the mod". | Level A reads them, off by default (`game_settings = false`). | Both true: the survey describes `main` before T31. With the flag off, the survey's statement still holds for a default install. |
| Why 209 and 210 come last | §5.2: "they were added late", stated as fact. | The same, marked as an inference from the enum order. | An inference either way. |
| Rumble's row on PC | §5.3: `PlatformOverrides` for Xbox and PS5, with different strings. | Inference 4: its row is in use on PC. | The survey's fact. This page's inference rests on it. |
| What the game writes for the PS5 toggles on PC | Not covered. | Inference 3: a `False` read at start carries no player intent, hence the baseline rule. | This page's own. Untested. |

No statement of the survey's is contradicted by evidence here. The only real disagreement is the visibility question, and both pages say that only a play session can settle it.

### Level A: follow the game's toggles (built, off by default)

- **What it does.** `config.lua`'s `game_settings = true` turns on stage (f), 25 seconds after start. Every 2 seconds, once the world has settled, it reads the three bool members (S1) from the non-default `IndianaGameUserSettings` object. A row is followed only once the player has changed it (see "The rule"). A followed row is sent to the DLL as `set game.rumble|game.adaptive_triggers|game.lightbar yes|no` on the command pipe. In the DLL, either side being off turns the feature off (Part 1, `[game]` in `ow2ds.ini`). When the DLL reconnects, the followed values are sent again.
- **Safety.** It obeys the safety rules like every other read:
  - it uses header members only (`names.lua` gives the line for each);
  - it waits for the settle period;
  - it writes a breadcrumb before each step (`gamesettings.find`, `.name`, `.rumble`, `.triggers`, `.lightbar`), and a step that killed a run is denied after that;
  - it reads a property only after reflection confirms it;
  - it skips the class default object;
  - it calls no getter and writes nothing.
- **The probe is separate.** With `probe = true` the report also prints the three values, whatever `game_settings` says; the probe is its own opt-in, read-only flag.
- **Files.** `ow2ds/game_settings.lua` holds the rule and has no UE4SS calls. `game.group_game_settings` does the reading. Tests: `test_game_settings.lua`, section 10 of `test_game.lua`, and section 8 of `test_main.lua`.

**The rule** (S1, inference 3):

- The first value read in a session is a baseline and is not sent.
- From the first read that differs from it, that row is followed both ways for the rest of the session.
- Within a session, only a player changing the row can produce that difference.
- What it misses: a choice saved in an earlier session (a player who turned rumble off last week starts this session with False as the baseline, so the DLL keeps rumble on), and a change made before the first read (25 seconds after start plus the settle period).
- The cost: to turn a feature off from the game's menu, the player turns the row on and then off. A row the player never touches leaves the mod's own setting in charge.

**Alternatives the IC may prefer:**

| Rule | What goes wrong |
|---|---|
| Mirror as read | Every PC player who never opened the menu gets triggers and light bar off (S1: the ini says False). |
| Mirror only `True` | One-way; it can never turn anything off, so it does nothing. |
| Mirror rumble as read, the other two by change | Reasonable if rumble's PC default is confirmed true (inference 4). This is a one-line change in `game_settings.lua`. |
| Watch the ini file instead of the object | It changes only when the game saves, and it is a second source of truth. |

**Also note.** `game.rumble no` silences the game's rumble and the audio haptics too (Part 1's reading of rule O6). If the IC wants the audio haptics to stay, the DLL's `haptics_silenced` stops checking `game_rumble`.

### Level B: reveal the hidden rows (not built; read-only probe instead)

**Why nothing is built.** A reveal needs a reflected switch that hides an `ESetting` row and can be put back. None exists (S3):

- `HiddenTags` and `PlatformRestriction` affect only OEI assets.
- `RuntimeCombinedSettingsList` is a pointer to a list asset. Adding entries to a nested struct array from Lua cannot be checked or undone safely. It would also be useless if the native build drops the rows again after reading the list (inference 1).
- Calling `SetControllerAdaptiveTriggersEnabled` changes a value; it does not reveal a row.
- `USettingsMenuWidget.bOverrideSettingsContent` and `OverrideSettingsList` (H :36030, :36031) are reflected, but they only choose which list the widget builds from. The rows are already in the list (S7), so this reveals nothing if the native build drops them.
- T36 looked in X for the filter itself (S8) and found no test on 209 or 210 that a write could turn off.

Under the ticket's rule (specific, reflected, reversible), there is nothing to write.

**The probe capture.** `probe = true`, then F8, now adds a section `== settings menu (read only)` to the report. Object lookups and property reads go through the usual breadcrumbed, reflection-checked steps. The nested row lists are struct arrays, which have no reflection to check against: each list is walked as one breadcrumbed step (a crash anywhere in it denies that whole walk next time), reading only header fields (`names.settings_fields`), and a null asset pointer is never asked its name. It lists:

- the three toggles' current values;
- the asset list `CombinedSettingsList`, walked down to every item's `SettingType`, `ESetting` and asset, with 110, 209 and 210 marked, then one line each: "listed", "NOT listed", or "unknown" when the walk was cut or no `ESetting` read as a number;
- the live settings subsystem, the list it points to, and its `HiddenTags`;
- with the menu open, the `SettingsMenu_BP_C` widget: how many `UserSettings` and `DisplayUserSettings` it holds, and the same walk of its `RuntimeCombinedSettingsList`. With the menu closed, it says to open Options and press F8.

It writes nothing. The walk is bounded (ticket T38, after an F8 on Settings > Controller hung the game thread on 2026-12-12 with the breadcrumb at `probe.settings.rows.walk`):
- it reads each array's size first, and never walks an array whose size is unknown or above 100,000;
- it takes elements by index, up to 256 per array, and uses `ForEach` only when index access fails, stopping it by raising as well as by returning `true`, because UE4SS does not document that `return true` stops a `TArray:ForEach`;
- depth is capped at 3 (category, group, item), and the whole F8 walk at 1,500 elements and 5 s;
- each cut is written as a `cut:` line, and a cut list reads "unknown", never "listed" or "NOT listed".

A cap bounds the number of calls into UE4SS, not the length of one call: a single native read that blocks still blocks. Tested against fakes in `test_probe_settings.lua` and `test_probe_walk.lua` (an array that ignores `return true` and claims 10^9 entries, and a list that contains itself).

**What to capture in a play session:**

1. Set `probe = true`.
2. Press F8 in game with the menu closed.
3. Open Options, go to Controls, and press F8.
4. Send back both `ow2ds_probe_*.txt` files and a screenshot of the controller section.

**How to read the result:**

| Asset list | Runtime list | Rows on screen | Meaning |
|---|---|---|---|
| listed | listed | yes | T30 is right and nothing is hidden. Level A is the whole answer. |
| listed | listed | no | The native widget build drops them. Only a native hook could reveal them (Level C2). |
| listed | NOT listed | no | Native code filters the list when it copies it. Same as above, one step earlier. |
| NOT listed | | no | The PC asset really lacks them, so T30's reading was wrong. A pak edit could add them, but native code may still refuse. |

### Level C: our own rows in the game's menu (T36: OEI pak recommended; Lua half built, off)

What the rows would carry: the DLL's live settings a player reaches for most, from `describe` (`docs/install.md`): `triggers.enabled`, `triggers.strength_scale`, `triggers.feel`, `haptics.gain`, `rumble.scale`, `lightbar.enabled`, `lightbar.brightness`, `lightbar.flashing`. `menu_rows.lua` lists them with their tags and ranges.

| Route | What it takes | Crash and patch risk | Other Unreal games | Values to and from the DLL |
|---|---|---|---|---|
| **C1'. OEI pak (recommended)** | A mod pak with (a) one `OEIBooleanSetting` or `OEIFloatSetting` asset per row, tag `OEIUserSetting.DualSense.<Row>`; (b) the game's `DefaultSettings` collection plus our assets; (c) `CombinedSettingsList` plus a DualSense group of `SubsystemAsset` rows; (d) a tag ini registering our tags; (e) label strings (below). Tools: an asset editor for cooked UE 5.4 assets with the game's `.usmap` (already on the PC, beside UE4SS), and an IoStore packer. Built for one row: see "The one-row pak". | Data only, on the path the game uses for 34 rows today (S7, S9); no Lua writes and no hooks. A bad asset fails at load, at startup or when Options opens, and is undone by deleting the pak. Patches: (b) and (c) replace the game's own copies, so a patch that changes either is shadowed by our stale copy (new game rows missing) until we rebuild; the build must be a script over a fresh extraction, run per patch. Unknown: that the game mounts our pak and registers our tags (S9 inferences). | The method carries over (find the game's data-driven settings, add rows by pak); the assets do not. Obsidian's other UE5 games may share the OEI plugin (unchecked). | Game to DLL: built. The Lua mod reads the subsystem's value maps (no calls, no writes) and sends live `set`s; the game saves the values in its own ini. DLL to game: not needed; the game's row is the in-game control, and `ow2ds_tool` stays for the rest. |
| C1. Pak edit with `ESetting` rows | Re-add 209 and 210 or new `ESetting` values to the list. | As C1', and it cannot work: the rows are already listed (S7) and native code drops them; there is no `ESetting` for our own settings. | No. | Through Level A only. |
| C2. Native hook on the menu build | Find and patch the native row builder (S8 did not find it), from our DLL or a UE4SS C++ mod. | The highest: game-thread native code, unreadable, found again on every patch, untestable off-line. Reveals only the game's two rows. | No; per game and per build. | Through Level A. |
| C3. Lua-built rows at runtime | From UE4SS Lua: construct OEI setting objects, add them to the subsystem's maps, and append rows to the widget's list, or point `OverrideSettingsList` at a constructed copy. | Many writes to nested struct arrays and maps, the kind that crashed earlier runs; no tag registration from Lua (new tags may be invalid). Patch risk: reflected names only, so moderate. | Partly: the approach, not the code. | As C1'. |
| C4. Injected UMG widget | Construct our own panel into the settings screen. | As T31 found: no widget class to build from, our own focus and gamepad navigation, writes into the widget tree. | The idea only. | Over the pipe. |
| C5. Outside the game | `ow2ds_tool config menu` plus Level A. | None new. | Yes, unchanged per game. | Already built. |

**Recommendation: C1', with C5 kept.** It is the only route that puts our own settings in the game's menu without game writes from Lua or a native hook, and the game does the drawing, gamepad navigation and saving. Its risks are a load failure (removed by deleting one pak) and a rebuild per patch, against C2 and C3, whose failures are crashes in the running game. C5 stays for every setting that is not a row, and for players without the pak.

**Labels.** Rows show `FLocString` text from the game's string tables. "Adaptive Triggers" (6564, 6565) and "Light Bar" (6566, 6567) exist in every language and can label `triggers.enabled` and `lightbar.enabled` at once. The others need strings of our own: either a string table of our own named by `StringTableName`, or additions to the game's table. How OEI string tables are stored and looked up is not yet known.

**What is built (prototype, off and unwired).**

- `ow2ds/menu_rows.lua`: the rows (tag, DLL id, type, range), the `set` line for a value (clamped to the DLL's range, two decimals), and the rule: these rows exist only with our pak, so the first value read is sent and then every change; nothing is sent without the pak. `replay()` gives the lines again for a reconnect or after `ow2ds.ini` is re-read.
- `game.group_menu_rows(all)`: finds the live (non-default) settings subsystem, reads `RuntimeBoolSettings` and `RuntimeFloatSettings` (reflection-checked, breadcrumbed `menurows.find`, `.name`, `.bools`, `.floats`; each map walk is one step), and returns our tags' values. It calls no game function and writes nothing. Each map walk is bounded as T38 bounds the probe's arrays: `Num()` is read first, a map whose size is unknown or above 100,000 is not walked, at most 256 entries are taken, and `ForEach` is stopped by raising as well as by returning `true`. As with T38, a cap bounds the number of calls into UE4SS, not one native call: a map that UE4SS cannot iterate natively could still block, which is why nothing runs this yet.
- Not in the probe. An earlier version of this branch added the map read to the F8 settings section; it was taken out on 2026-12-12 because a `TMap` walk through UE4SS is unproven and F8 captures must not risk the game thread (three broken launches that day). A capture of the maps belongs in its own flag, in its own launch, once the pak work is approved.
- Tests: `test_menu_rows.lua` (85): the rows, the lines, the rule, the reader against fakes, and the bounds (a map claiming 10^9 entries is not walked; a `ForEach` that ignores `return true` stops after the claimed size; a map without a size is not walked; a map of 1,000 is cut at 256).
- Not wired: running it needs a `game_menu = false` flag in `config.lua` and a stage in `main.lua` that polls `group_menu_rows()` every 2 seconds after the settle period, sends `observe()`'s lines, and sends `replay()` on reconnect, like stage (f) for Level A. Both files belong to other tickets today; the hook is about ten lines.

**The one-row pak (built 2026-12-12, not installed).** The IC approved UAssetAPI and retoc for the Mac on 2026-12-12 (option 1 of the earlier decision). The first pak carries one row, "Adaptive Triggers", to prove the route before the floats and the strings.

- **Recipe**: `tools/menu-pak.py build` (Python, standard library; tests in `tools/tests/test_menu_pak.py`, 17, on hand-written assets). Input: a legacy extraction (`retoc to-legacy`) of three game assets, `CombinedSettingsList`, `DefaultSettings` and `AimAssistEnabled` (the template, a boolean setting whose properties are exactly `bDefaultValue`, `DisplayName`, `Description`, `SettingTag`), plus `tools/menu-pak-rows.json`. Per row it writes a copy of the template as `/Game/Mods/OW2DualSense/DS_TriggersEnabled` (tag `OEIUserSetting.DualSense.TriggersEnabled`, strings 1/6564 and 1/6565, default true), appends it to `DefaultSettings.SettingAssets`, and inserts a copy of one of the list's own `SubsystemAsset` items pointing at it right after `EnableLightbar` in the controller group. New imports are appended, so no existing reference moves. Then it writes `Arkansas/Config/Tags/OW2DualSense.ini` into a legacy `.pak` (`tools/game-menu/pakfile`, repak) and packs the three assets into an IoStore container beside it with `retoc to-zen`. Output: `z_OW2DualSense_P.pak`, `.utoc`, `.ucas`, uncompressed.
- **Helpers**, built from this repo: `tools/game-menu/assetjson` (C#, UAssetAPI 1.1.0 by project reference: `.uasset` to JSON and back with the `.usmap`) and `tools/game-menu/pakfile` (Rust, repak pinned by commit). retoc 0.1.5 is built from its source release. Versions, URLs and SHA-256 of every download are in the incident's T36 progress file.
- **Not in git**: the extraction, the JSON, and the pak are the player's own game data; `.gitignore` covers `*.utoc`, `*.ucas`, `*.pak`, `*.uasset`, `*.uexp`, `*.usmap` and the helpers' build folders.

**Offline checks (all on the Mac, 2026-12-12).**

| Check | Result |
|---|---|
| UAssetAPI round trip of the three unedited assets (`.uasset` to JSON and back) | `.uexp` byte-identical; JSON identical; `.uasset` differs only in the 4-byte name-hash slots after each name (retoc writes zeros there, UAssetAPI the real hashes). |
| Tests of the recipe | 17 pass: the row checks, the clone, the registration, the insertion and renumbering, refusals (wrong template, missing anchor, a second registration), the meaning-level diff, the ini text, and that each row's tag is one `menu_rows.lua` reads. |
| `retoc verify` and `retoc info` on our container | verified; TOC version and container header version match the game's (`OnDemandMetaData`, `NoExportInfo`); 3 packages; directory index present. |
| Our container read back (`retoc to-legacy` with the game's containers present, then `menu-pak.py diff` against the game's originals) | `CombinedSettingsList`: two added imports, one added dependency, one added item at controller group index 10 (after `EnableLightbar` at 9). `DefaultSettings`: two added imports, one added dependency, `SettingAssets[110]` added. Nothing else differs. What we wrote and what reads back are identical. |
| New asset read back | class `OEIBooleanSetting`, `bDefaultValue` true, DisplayName 1/6564, Description 1/6565, tag `OEIUserSetting.DualSense.TriggersEnabled`. |
| CUE4Parse (the extractor's reader, `tools/extract-data`, built offline from the NuGet cache) | Mounts our container with the global one; all three packages parse; our list item and our `SettingAssets` entry resolve to `/Game/Mods/OW2DualSense/DS_TriggersEnabled`. (References into the game's own packages print as null there because only the global container was mounted.) |
| The ini pak | `ow2ds_pakfile list`: version V11, mount `../../../`, one file `Arkansas/Config/Tags/OW2DualSense.ini` with one `GameplayTagList` line. |
| Determinism | Two builds from the same inputs are byte-identical. |

What no offline check can show: that the game mounts a container from `Paks/~mods` and lets ours shadow its two assets; that it reads a tag ini from a mod pak, so our tag is valid when the asset loads; that the native menu code draws a `SubsystemAsset` row of ours (the same path draws `MouseSmoothing` today, S7) and does not drop it as it drops 209 and 210; that strings 6564 and 6565 show as "Adaptive Triggers" and its description; and that the game saves our value in `GameUserSettings.ini`.

**One-launch test (for the BD to install and the IC to play; never in the recording launch).**

1. With the game closed, back up `%LOCALAPPDATA%\Arkansas\Saved\Config\Windows\GameUserSettings.ini`.
2. Copy the three files `z_OW2DualSense_P.pak`, `.utoc` and `.ucas` into `<game>\Arkansas\Content\Paks\~mods\` (make the folder). Nothing else changes; the Lua mod and the DLL are not involved.
3. Start the game, open Options, Controls, the controller group.
4. Look for: a row "Adaptive Triggers" (the game's own string) with an on/off control, placed after where Light Bar would be. Toggle it off, back out of Options (applying if asked), quit the game.
5. Check `GameUserSettings.ini`: `RuntimeBoolSettings` should now hold `(TagName="OEIUserSetting.DualSense.TriggersEnabled")`, with `()` for off (the game writes false that way) or `(bValue=True)`.

| What is seen | What it means |
|---|---|
| The row shows, toggles, and its value is in the ini | C1' works end to end; next, the Lua reader's capture in its own launch, then the floats and strings. |
| Game starts, Options opens, no row; other controller rows unchanged | The container mounted but the row was dropped (native filter or a failed load of our asset), or the container did not mount. The shipping build writes no engine log (`Saved\Logs` is empty on the PC), so this launch cannot tell these apart; the next step would be a read-only UE4SS check, in a later launch, for our asset object (`DS_TriggersEnabled`) and our tag. |
| A row with an empty or wrong label | Mounted and drawn; the `FLocString` lookup needs more than table and id (a `StringTableName`). |
| Controller group missing rows, or Options empty | Our copy of the list loaded but is wrong. Remove the pak. |
| Crash at start or when Options opens | Remove the pak; send the newest folder under `%LOCALAPPDATA%\Arkansas\Saved\Crashes` and `UE4SS.log`. |
| The row draws but the ini gains no entry for our tag | The tag ini in the pak was probably not read, so the tag is invalid and the value is not saved under it. |

**Undo**: with the game closed, delete the three files. Optionally restore the ini backup; a leftover entry for our tag is otherwise unused (not tested whether the game logs it).

**Building on the player's machine (needed before release).** A prebuilt pak would hold edited copies of two of the game's assets, so it cannot ship; the player builds it from their own install. Two of the three assets (`CombinedSettingsList`, `DefaultSettings`) are Oodle-compressed in the game's containers (checked in the `.utoc` block table; the template is not), and the game has no separate Oodle library to borrow: Oodle is linked into the game's executable. Every player-side route therefore needs an Oodle decoder:

1. Our extractor (CUE4Parse) with `OodleHelper`, which downloads Epic's Oodle library from github.com/WorkingRobot/OodleUE at build time, as FModel and other community tools do. Then the extractor writes the decompressed packages for `retoc to-legacy`, or legacy assets directly, and the rest of the recipe runs unchanged; retoc itself never needs Oodle, because it only reads uncompressed input and writes an uncompressed container. Cost: a download from a third-party mirror of Epic's library on every player's machine, with a pinned hash; the licence position is the IC's call.
2. retoc on Windows with `oo2core_9_win64.dll` from the same mirror. Same download question as 1, plus a second tool for players.
3. An open-source Oodle decoder (for example a reimplementation of the Kraken family) inside our own extractor. Cost: unverified that one covers the compressor these blocks use, or that its licence suits; no download at build time.
4. Build the rows at runtime instead (C3). No Oodle, but the risks in the table above.

On the Mac, today, the build used the approved `liboo2coremac64.2.9.10.dylib` through retoc. Not decided; see the T36 Report.

### What only a play session can confirm

- That the three bool members read as Lua booleans through UE4SS. (The getters are not called, so this rests on the property read.)
- When the game writes a row's new value into the object: when the row changes, or only on Apply or Back. Level A sees whatever the object holds every 2 seconds.
- Whether the rows show on PC at all, and the probe capture rows above.
- The ini's rumble value on a fresh PC install (inference 4).
- That walking the list asset's nested struct arrays works through UE4SS `ForEach`. It is in the probe only, which is off by default and breadcrumbed.
- That UE4SS can walk the subsystem's `TMap<FGameplayTag, ...>` value maps (`Num()`, then `TagName` on the key and `bValue` or `Value` on the value). Not captured yet; see "What is built". If it cannot, C1' needs another read (the reflected `GetSetting...Value` getters, a call).
- For C1': that the game mounts a mod pak placed under `Paks`, that a tag ini in it registers our tags, and that a `SubsystemAsset` row of ours draws and saves. The one-launch test above checks all four.
