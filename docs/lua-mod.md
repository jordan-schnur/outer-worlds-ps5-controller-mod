# The Lua mod

`lua/OW2DualSense/` is a UE4SS Lua mod (RE-UE4SS, Lua 5.4; v4.0.0-40). It reads the game's PS5 trigger and light bar data, follows the player's weapon and state, and writes protocol lines (see "The pipe protocol" in `architecture.md`) to `\\.\pipe\ow2ds`. It also swaps the game's Xbox button icons for its own PlayStation ones.

## Why it is built the way it is

Run 4 crashed the game about a second after the player loaded in: an access violation (reading address 0x10) on the game thread, 77 UE4SS frames deep in the Lua VM. `pcall` cannot catch that. The only code running then was a 100 ms poll reading the pawn and weapon by guessed names. So:

- **Only SDK names.** Nothing is read that the SDK headers (UE4SS's C++ header dump of the running game) or the live object dump (run 5, taken in gameplay) do not define. Every name is in `names.lua` with its header and class.
- **Reflection before access.** A property is read only after checking it is in the object's reflected property list (class and supers); a function is called only if it is on a short allowlist and in the class's reflected function list. UE4SS returns a non-nil placeholder, printing as `TrivialObject: <address>`, for a property that does not exist; `game.is_real` rejects it.
- **Breadcrumbs.** Before every kind of object access the mod writes a step id to `ow2ds_breadcrumb.txt` and flushes it, and clears it to `idle` after the group of steps returns. If the next start finds it not `idle`, the log says `previous run died during: <step>` at error level, and that step goes onto `ow2ds_denylist.txt` and is skipped from then on. Delete the denylist to re-enable. The same access has the same step id in every polling group (`player.pc`, `player.pawn`, `player.equip`, `player.weapon`), so one crash denies it everywhere. A game exit in the middle of a step would look like a crash and deny that step; delete the denylist if that happens.
- **Minimum live access.** The two data assets are loaded once, converted fully into plain Lua tables, and never touched again. Object handles are re-resolved on every poll and never kept across polls. Each tick runs one group of reads, round-robin (release, weapon, release, light bar), so a steady poll writes about 5 to 10 tiny breadcrumb updates a tick, in place on a file kept open, with no fsync; the poll is every 250 ms by default.
- **Staged.** Five stages, each behind its own flag in `config.lua`, activate in order five seconds apart, so the logs and the breadcrumb show how far a run got: (a) `data`, (b) `triggers`, (c) `release`, (d) `lightbar`, (e) `glyphs`. A stage that raises a Lua error switches itself off and the others continue.

## Layout

| File | Role |
|---|---|
| `Scripts/main.lua` | Entry point and wiring. Runs under `pcall`. |
| `Scripts/config.lua` | The user's settings. Invalid values fall back to defaults. |
| `Scripts/ow2ds/names.lua` | Every game-side name with its header and class. |
| `Scripts/ow2ds/modes.lua` | The header's enums (`EAdaptiveTriggerMode`, `EFireMode`, `EAdaptiveTriggerProfileType`, `ELightBarEffectType`, `ELightBarStateName`, `EStateOfBeing`) and the fire-mode mapping. Pure. |
| `Scripts/ow2ds/profile.lua` | `FAdaptiveTriggerProfile` table to a `trigger` line, with clamping. Pure. |
| `Scripts/ow2ds/lightbar.lua` | `FLightBarStateData` to a `lightbar` line. Pure. |
| `Scripts/ow2ds/datatables.lua` | Plain-table form of the two assets, and the weapon-to-profile selection. Pure. |
| `Scripts/ow2ds/state.lua`, `poller.lua` | Event state machine and snapshot diffing. Pure. |
| `Scripts/ow2ds/breadcrumb.lua`, `stager.lua` | Crash attribution and denylist; stage timing. Pure with injected IO. |
| `Scripts/ow2ds/glyph_swap.lua` | Preconditions, already-swapped detection and restore plan for the icon swap. Pure. |
| `Scripts/ow2ds/tabledump.lua`, `probe_logic.lua`, `settings.lua`, `log.lua`, `pipe.lua` | Report text, report paths and caps, config, logging, the pipe client. Pure. |
| `Scripts/ow2ds/game.lua` | The only reader of game objects, and the only writer (`game.set`). |
| `Scripts/ow2ds/glyphs.lua`, `probe.lua` | The icon swap; the read-only probe. |

## Access paths, with evidence

"Header" is the UE4SS SDK header dump. "Dump" is the live object dump from a gameplay session (run 5). Neither shows return types or const; the dump does show each function's parameters, and each function below has a `ReturnValue` and no other parameter.

**Weapon.** `IndianaPlayerController` (class found by `FindFirstOf`; dump: `IndianaPlayerController_BP_C`) → `Pawn` (header `AController`; dump `/Script/Engine.Controller:Pawn`) → `EquipmentComponent` (header `AIndianaCharacter`; dump confirmed; the pawn's `PlayerEquipment` subobject is a `PlayerEquipmentComponent`, a child of `EquipmentComponent`) → `EquippedWeapon` (header and dump `UEquipmentComponent`) → a `UWeapon`.

**Which trigger mode a weapon has.** The headers contain no property that holds an `EAdaptiveTriggerMode` on any weapon class. What they do contain: `UWeapon.PrimaryMode` (a `UWeaponMode*`; dump confirmed), and `UFireMode : URangedMode : UWeaponMode` with a `FireMode` property of type `EFireMode` (None 0, Automatic 1, Burst 2, Charge 3, SemiAutomatic 4, BurstCharge 5). The names of the five ranged values equal the names of five `EAdaptiveTriggerMode` values. The dump shows weapon mode objects of classes `FireMode_Handgun_C`, `FireMode_LongGun_C`, `FireMode_HeavyWeapon_C` (children of `FireMode_Base_C`, whose parent is `/Script/Arkansas.FireMode`) and, for melee weapons, `MeleeMode_Light_C` (a `UMeleeMode`). **The mapping from `EFireMode` and a melee mode object to `EAdaptiveTriggerMode` is an inference from those matching names, not something the headers state.** The mode's class chain is read, and `FireMode` is read only if the chain contains `FireMode`; a melee chain gives `Melee`.

**The weapon's name as the custom-table key.** `UItem.Name` is an `FLocString` (header `UItem`, dump confirmed; `OEIText.hpp`: `int32 StringTableID`, `int32 StringID`, `FName StringTableName`). `CustomWeaponTriggerProfiles` is keyed by `FLocString`. A key is rendered as `<StringTableName>/<StringTableID>:<StringID>`, for example `Items/7:99`. The weapon's `Name` is looked up in the custom table first, then its mode in the common table. That order is also an inference: the headers do not say how the PS5 subsystem chooses. Both the keys and a hit or miss are logged on the first sight of each weapon, so run 6 will show real keys.

**Which profile goes to which trigger.** `FWeaponTriggerProfiles { MainFireProfile; AlternativeFireProfile }`. Nothing in the headers says which physical trigger either is for. The mod sends `MainFireProfile` to the right trigger and `AlternativeFireProfile` to the left (primary and alternative fire). The `UWeapon` has `PrimaryMode` and `SecondaryMode`, which supports that reading, but it is not proven.

**Reload and holster.** Only functions: `UWeapon::IsReloading()` and `UWeapon::IsHolstered()` (header; dump shows each with only a `ReturnValue`). There is no reflected state; `UWeapon` has the delegates `StartReloadDelegate`, `StartHolsterDelegate` and others, but a delegate is not state. The mod calls the two getters.

**Death.** `AIndianaCharacter.HealthComponent` (header, dump) → `UHealthComponent::GetStateOfBeing()` (dump: enum `ReturnValue` only). `EStateOfBeing`: Healthy 0, GoingDown 1, Downed 2, Dying 3, Dead 4. The mod treats 2 and above as dead; that threshold is a choice. The player-death delegates (`OnCharacterDeath`, `OnDowned`) exist only as delegates.

**Pause.** `AWorldSettings.PauserPlayerState` (header `Engine.hpp`, dump `/Script/Engine.WorldSettings:PauserPlayerState`) is set while the game is paused (Unreal's own pause mechanism; that it is what this game uses is not proven). The live object is an `IndianaWorldSettings` (several exist, one per loaded level; any non-null means paused).

**Loading and level transitions.** No reflected state found. When no player controller can be found (a loading screen) the mod sees no weapon and releases the triggers, which is the only signal it has for this.

**Light bar.** `UArkansasLightBarData` has `DefaultColour`, `DamageLightBarData`, `LightBarStates`; the soft pointer to it is `ULightBarSettings.LightBarDataAsset` (on `/Script/ArkansasLightBar.Default__LightBarSettings`; dump confirmed; it is not on the subsystem). Signals:

| State | Path | Status |
|---|---|---|
| Default colour | `DefaultColour` of the loaded asset | Implemented: shown when no state is active (`default_lightbar` in config overrides it) |
| `TacticleTimeDilation` | `AIndianaPlayerCharacter.TacticalTimeDilationComponent` (header, dump) → `UTacticalTimeDilationComponent::IsTTDActive()` | Implemented |
| `NRayScanner` | `UEquipmentComponent::IsUsingNRayScanner()` | Implemented |
| `ShieldProjector` | `UEquipmentComponent::IsGadgetActivated()` while `EquippedGadget`'s class chain contains `Gadget_Shield` (`UGadget_Shield_C`) and the scanner is not active | Implemented; the class-name test is an inference |
| `MedKit` | only the delegate `UEquipmentComponent.OnMedKitUsedDelegate` and `UMedKitComponent` toxicity events | **Not implemented**: no reflected state |
| `ZyraniumPoisoning`, `ZyraniumProximity` | only `AIndianaCharacter.OnHazardOccupancyChange (Character, bInside, EZyraniumType)` | **Not implemented**: delegate only |
| Damage (`DamageLightBarData`) | only `FIndianaCharacterOnCauseDamage` / `OnPlayerTakeDamage(const FCauseDamageInfo&)` | **Not implemented**: delegate only |

When states overlap the higher shows; the order (poisoning, proximity, time dilation, N-ray, shield, med kit) is the design guide's suggestion, not the game's.

**Icons.** `UGlobalUIData` (header; dump: one instance, `/Game/UI/GlobalUIData.GlobalUIData`, found with `StaticFindObject`, no scanning) has `PCMouseData`, `XboxControllerData`, `SonyControllerData`, each a `UIndianaUIControllerIconsData*` (an `ObjectProperty`; dump confirmed). The three icon assets are loaded on PC: `/Game/UI/ControllerIcons/PCMouseIcons`, `XboxOneControllerIcons`, `SonyControllerIcons`.

**Trigger and light bar assets.** `UAdaptiveTriggerSettings.AdaptiveTriggerData` and `ULightBarSettings.LightBarDataAsset` are `TSoftObjectPtr`s on the class default objects (`/Script/ArkansasAdaptiveTriggers.Default__AdaptiveTriggerSettings`, `/Script/ArkansasLightBar.Default__LightBarSettings`; dump confirmed). Neither asset is loaded on PC, so the mod loads them with `LoadAsset` on the game thread. `FAdaptiveTriggerProfile` fields (`D11AdaptiveTriggers.hpp`): `ProfileType` (None 0, SlopeFeedback 1, Feedback 2, Vibration 3, Weapon 4, MultiPositionFeedback 5, MultiPositionVibration 6), int32 positions, strengths, amplitude and frequency, `MultiPosFBStrengths` and `MultiPosVibeAmplitudes` as single-value structs (one value for all ten zones), `MultiPosVibeFrequency`, `Priority`. There is no enable flag in the struct.

## Staging and flags

`config.lua` has `data`, `triggers`, `release`, `lightbar`, `glyphs` and `probe`. At 5, 10, 15, 20 and 25 seconds after start the stages activate: (a) load and convert the data, write `ow2ds_data_<n>.txt`; (b) read the weapon and send trigger lines; (c) release both triggers when paused, reloading, holstered, dead, or with no player; (d) light bar; (e) the icon swap, which also waits for the 20-second timer below. The triggers are scaled and capped by the DLL.

## The icon swap

Preconditions, all checked, each failure logged with which one: the holder is valid; both properties are reflected members of the class; both are `ObjectProperty` (a soft reference stops the run and logs what the value looks like); both values are real, valid objects with a readable path, of the same class, and not already the same object. The write sets `XboxControllerData` to the object `SonyControllerData` holds, reads it back, and logs before and after paths. The original is remembered so a second run says "swapped by this mod already", and F7 restores it (and swaps again on a second press) only if the holder and the original icon data are found again by path and valid. Every 30 seconds the swap is re-checked read-only, and re-applied if the game reverted it, three writes in all. Widgets already built keep the icons they resolved, so prompts may update only for newly created widgets.

Order of a run: 20 seconds after the player controller (`IndianaPlayerController`, which the main menu does not use) first appears the probe report (if enabled) is written and closed; five seconds later the swap runs. The small report `ow2ds_glyphs_<n>.txt` is flushed after every line and holds the "about to write" line before the write, so a crash leaves the intent on disk.

**The mod's only game writes** are the swap and its restore, both `game.set` on the property `XboxControllerData`. `game.set` refuses any other property name, an invalid object, a default object, a class that cannot be reflected, a property that is not a reflected `ObjectProperty`, and a value that is not a valid object. A test checks the source for exactly one assignment to a game object.

## Run the tests

```
cd lua && for t in tests/test_*.lua; do lua "$t" || exit 1; done
```

## What the tests verify

Plain `lua`, with stubs and fake objects:

- The header's enum numbers; every profile type to its protocol line, clamping, single-value multi-position fields expanded to ten equal zones, every `off` outcome; light bar lines from `FColor`; weapon-to-profile selection (custom entry by `FLocString` key first, then the mode; numeric enum keys); conversion of assets into plain tables.
- The state machine and poller: equip, unequip, reload, holster, pause, death, level change, light bar priority and default colour, duplicate suppression, replay after reconnect.
- The breadcrumb: written before each step, cleared to idle, rewritten in place at a fixed width, a previous crash logged at error level, that step denied for the run and persisted on the denylist, and skipped without running. The write count per step. The stager's order and a failed stage.
- `game.lua` against fake objects: each polling group returns the right values and writes a breadcrumb before every step; a property the class does not declare is never indexed; a class that cannot be reflected is not read; the placeholder is absent; only allowlisted functions that the class declares are called; a denied step is skipped while its neighbours run; no handle survives a poll; the data load reads each asset once and the asset objects are not touched again, retries only every 30 seconds, gives up after ten attempts.
- The icon swap: each failed precondition writes nothing and says which; flush before write; restore; F7; re-check and the three-write cap; `game.set` refusals; one assignment in the whole source.
- `main.lua` under stubbed UE4SS (all nil, all raising, no `LoopAsync`) does not raise and stays quiet; a crash left in the breadcrumb is attributed at start-up; stages activate in order; with a fake player a weapon's profiles reach the right and left triggers, a reload and a pause release them; the swap follows the probe report by about five seconds.
- Every protocol line emitted is checked by `tests/helper.lua`, a validator of the protocol table.

## What is still unverified

From the headers and dump but never run:

- That the mod's reads and function calls work through UE4SS Lua: an `EnumProperty` read as a number, a `StructProperty` (`Name`, the profile structs) read field by field, the `TMap:ForEach` conversion of both assets, a null `ObjectProperty` reading as nil or an invalid object, `IsValid` on all of these, the soft pointer's Lua form (several readings are tried and the one that worked is logged), `LoadAsset` accepting that path, the getters returning booleans and an enum number.
- The inferences above: `EFireMode` and melee mode to `EAdaptiveTriggerMode`; custom table first then common; `MainFireProfile` right and `AlternativeFireProfile` left; `PauserPlayerState` meaning paused; Downed or worse meaning dead; the shield gadget's class name.
- Whether swapping `XboxControllerData` changes the prompts, and when widgets pick it up.
- `os.clock` as the pipe's retry clock; opening the pipe with `io.open(path, "w")` (worked in run 1); the DLL tolerating the 2-second `hello 1` keepalive.
- The empty-magazine rule in the design guide is not implemented (the headers have `UWeapon::IsEmptyAndNeedsReload()`; adding it is one more getter).

## UE4SS APIs, against docs.ue4ss.com

Confirmed from the docs: `LoadAsset(path)` (one string; game thread only; return value undocumented, so the mod looks the asset up with `FindAllOf` afterwards); both `RegisterKeyBind` overloads (`Key.F8` and `Key.F7` are not listed on the page, so the mod checks they exist); `UEnum:ForEachName(function(name, value))`; `UStruct:GetSuperStruct()`, `ForEachProperty(function(property))`, `ForEachFunction(function(function))`; `UObject:GetFullName/GetFName/GetClass`, property access by name; `TArray:ForEach`, `TMap:ForEach(function(key, value))` with `:get()`; `Property:GetFullName/GetFName`; `LoopAsync(ms, cb)` (return `true` stops; the thread is undocumented, so each poll hops to the game thread with `ExecuteInGameThread`).

Not confirmed from the docs: `IsValid`, `FindFirstOf`, `FindAllOf`, `StaticFindObject` (all worked in earlier runs), `ExecuteInGameThread`, and whether `RegisterKeyBind` callbacks run on the game thread.

## The probe

Set `probe = true` (or run the installer with `-Probe`). Reports are numbered and never overwrite: `ow2ds_probe.txt`, `ow2ds_probe_2.txt`, ... beside the mod, or beside `probe_path`. Press F8 in game, or wait: one report is written 20 seconds after the player controller appears. A run is read-only, goes through the same breadcrumbed steps, stops at 15 seconds or 2 MB and says so. It lists: the enums with names and values; the members of the header classes it relies on; both data assets as read into plain tables; a live trace of every step of the release, weapon and light bar groups with what each returned (including the weapon's name key, mode class chain, `FireMode` value, and the pause state); and the icon holder's properties and decision. There are no scans of the object array and no keyword searches.

What to send back: every `ow2ds_probe*.txt`, `ow2ds_data_*.txt`, `ow2ds_glyphs_*.txt`, `ow2ds_breadcrumb.txt` and `ow2ds_denylist.txt` if present, the UE4SS log, and the DLL log. Take one report at the main menu, one with a weapon out, and one while reloading.
