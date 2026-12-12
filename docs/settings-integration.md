# Settings inside the game's own menu

The mod is meant to serve many games: one DLL that knows only the controller, and a game pack per game (today the Lua mod) that knows the game. This page has two parts. The first is the pattern every game repeats: what the DLL already offers any game, and the three levels of investigation each new game needs. The second is that investigation for The Outer Worlds 2: how its settings menu is built, why its PS5 controller rows (adaptive triggers, light bar) do not show on PC, and what its game pack does about them. Every claim is either a **source** (a header line, the object dump, or an extracted asset value) or an **inference**, and the two are kept apart.

Paths: "H" is the UE4SS SDK header dump in `.recon/sdk/` (`Arkansas.hpp` unless another file is named). "D" is the live object dump of a gameplay session, `.recon/run5/UE4SS_ObjectDump.txt`; line numbers are `grep -an` lines. "A" is the game's assets as extracted by T30, reported in `docs/coverage.md` §5.1 to 5.3 on branch `ow2ds/T30-coverage`. I did not extract the assets again, so A values are second-hand.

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
| C. Our rows in the game's menu | Can the mod's settings live in the game's own menu? | The options: a pak edit of the menu data, a native hook on the menu build, an injected widget, or the external menu plus pack-defined rows. The default answer is the external menu. | What the engine and the menu code allow, and the crash history of that game. |

A new game's pack starts with Level A only if the toggles are reflected, plain values, and does Level B as a read-only capture first, as below.

## Part 2: The Outer Worlds 2

### Short answer

- The two rows exist in the game's data, and the asset lists them for every platform (A). Nothing reflected hides them, so whatever hides them on PC is native code, which UE4SS Lua cannot see or change safely (inference).
- The game's toggle values can be read safely: they are three plain bool members of the settings object. The mod can follow them (Level A, built, **off by default**: `game_settings = false` in `config.lua`).
- No safe, reflected and reversible way to reveal the rows exists, so Level B is a read-only probe capture instead. It shows, in one F8 report with the menu open, whether the rows reach the menu's own runtime list.
- Level C (our rows inside the game's menu) is design only. The recommendation is to keep `ow2ds_tool config menu` plus Level A, and revisit after the probe capture.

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

### Inferences

1. **The rows are hidden by native code, not by data.** The PC asset lists both rows with no platform condition (S4). The only reflected switches (`PlatformRestriction`, `HiddenTags`) apply to OEI assets, not to `ESetting` rows (S3). What remains is native C++ in the menu build. A likely candidate is a check on whether the feature's subsystem exists: on PC, none of the four is ever created (S5). This is not verified; the code is not readable.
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

### Level C: our own rows in the game's menu (design only)

| Option | How | Cost and risk |
|---|---|---|
| C1. Pak mod of the list assets | Ship an edited `CombinedSettingsList` and `Settings_1` with extra `ESetting` rows. | A second install artefact, rebuilt on every game patch. It cannot add rows the game has no `ESetting` for (light bar brightness, our scales), and it fails if inference 1 holds. |
| C2. A UE4SS C++ hook on the native menu build | Find the native function that builds rows, by signature scan, and stop it skipping 209 and 210. | This is the class of change that crashed earlier runs (a game-thread hook). It breaks on patches and cannot be tested off-line. It reveals only the game's two rows, not ours. |
| C3. A widget of our own, injected from Lua | Construct a UMG panel into the settings screen and drive the DLL over the pipe. | No widget class to build from is known. The input focus and gamepad navigation would be ours to get right, and it writes into the game's widget tree. This is the highest risk. |
| C4. Repurpose an existing hidden row | Take an `ESetting` the PC menu does not show and change its strings. | Depends on C1 or C2 anyway, and confuses the game's own save. |
| C5. Keep settings outside the game | `ow2ds_tool config menu` (live, all settings, including any the game pack defines with `define`) plus Level A for the game's own toggles. | Not in the game's menu, which was the ideal, but it covers every setting today with no new game writes. |

**Recommendation: C5 now.** After the probe capture:

- If the rows already show (first row of the Level B table), turn Level A on by default once the IC has tested it.
- If the native build drops them, only C2 can reveal them. It should go to the IC as its own decision, with the crash history in `docs/lua-mod.md`.
- C1 and C3 cost more than they give.

### What only a play session can confirm

- That the three bool members read as Lua booleans through UE4SS. (The getters are not called, so this rests on the property read.)
- When the game writes a row's new value into the object: when the row changes, or only on Apply or Back. Level A sees whatever the object holds every 2 seconds.
- Whether the rows show on PC at all, and the probe capture rows above.
- The ini's rumble value on a fresh PC install (inference 4).
- That walking the list asset's nested struct arrays works through UE4SS `ForEach`. It is in the probe only, which is off by default and breadcrumbed.
