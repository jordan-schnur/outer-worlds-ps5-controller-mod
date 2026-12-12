# The Lua mod

`lua/OW2DualSense/` is a UE4SS Lua mod (RE-UE4SS, Lua 5.4; v4.0.0-40). It reads the game's PS5 trigger and light bar data, follows the player's weapon and state, and writes protocol lines (see "The pipe protocol" in `architecture.md`) to `\\.\pipe\ow2ds`. It also swaps the game's Xbox button icons for its own PlayStation ones.

## Why it is built the way it is

Run 7 crashed the game again, as the player loaded into gameplay: an access violation reading `0xffffffffffffffff` on the game thread, 56 UE4SS frames deep. The breadcrumb read `release.pauser|PauserPlayerState`, the read of `WorldSettings.PauserPlayerState` on the `IndianaWorldSettings` objects that `FindAllOf` returned. That read had run for three minutes in run 6, so the likeliest cause is a stale world-owned object during a level load, which `IsValid()` did not catch. The pause read is gone, a settle guard keeps the mod's hands off the world during a load (below), and the audit of what remains is in "Access audit".

Run 4 crashed the game about a second after the player loaded in: an access violation (reading address 0x10) on the game thread, 77 UE4SS frames deep in the Lua VM. `pcall` cannot catch that. The only code running then was a 100 ms poll reading the pawn and weapon by guessed names. So:

- **Only SDK names.** Nothing is read that the SDK headers (UE4SS's C++ header dump of the running game) or the live object dump (run 5, taken in gameplay) do not define. Every name is in `names.lua` with its header and class.
- **Reflection before access.** A property is read only after checking it is in the object's reflected property list (class and supers); a function is called only if it is on a short allowlist and in the class's reflected function list. UE4SS returns a non-nil placeholder, printing as `TrivialObject: <address>`, for a property that does not exist; `game.is_real` rejects it.
- **Breadcrumbs.** Before every kind of object access the mod writes a step id to `ow2ds_breadcrumb.txt` and flushes it, and clears it to `idle` after the group of steps returns. If the next start finds it not `idle`, the log says `previous run died during: <step>` at error level, and that step goes onto `ow2ds_denylist.txt` and is skipped from then on. Delete the denylist to re-enable. The same access has the same step id in every polling group (`player.pc`, `player.pawn`, `player.equip`, `player.weapon`), so one crash denies it everywhere. A game exit in the middle of a step would look like a crash and deny that step; delete the denylist if that happens.
- **Minimum live access.** The trigger and light bar data come from a local file, `ow2ds_data.lua` (below), not from the running game; loading the assets in game is a separate flag that is off by default. If it is on, the assets are loaded once, converted fully into plain Lua tables, and never touched again. Object handles are re-resolved on every poll and never kept across polls. Each tick runs one group of reads, round-robin (release, pause, weapon, release, light bar), so a steady poll writes about 5 to 10 tiny breadcrumb updates a tick, in place on a file kept open, with no fsync; the poll is every 250 ms by default.
- **Staged.** Nine stages, each behind its own flag in `config.lua`, activate in order five seconds apart, so the logs and the breadcrumb show how far a run got: (a) `data`, (b) `triggers`, (c) `release`, (d) `lightbar`, (e) `glyphs`, (f) `game_settings` (off by default), (g) `pause` (30 s), (h) `rechamber` (35 s), (i) `block` (40 s, off by default). A stage that raises a Lua error switches itself off and the others continue.

## Layout

| File | Role |
|---|---|
| `Scripts/main.lua` | Entry point and wiring. Runs under `pcall`. |
| `Scripts/config.lua` | The user's settings. Invalid values fall back to defaults. |
| `Scripts/ow2ds/names.lua` | Every game-side name with its header and class. |
| `Scripts/ow2ds/modes.lua` | The header's enums (`EAdaptiveTriggerMode`, `EFireMode`, `EAdaptiveTriggerProfileType`, `ELightBarEffectType`, `ELightBarStateName`, `EStateOfBeing`) and the fire-mode mapping. Pure. |
| `Scripts/ow2ds/profile.lua` | `FAdaptiveTriggerProfile` table to a `trigger` line, with clamping. Pure. |
| `Scripts/ow2ds/lightbar.lua` | `FLightBarStateData` to a `lightbar` line. Pure. |
| `Scripts/ow2ds/feel.lua` | The fire mode's timing, plus the weapon's entry in the per-weapon table `ow2ds_feel.lua` when there is one, to a `triggerfeel` line; checks that table (`docs/trigger-feel.md`). Pure. |
| `Scripts/ow2ds/datatables.lua` | Plain-table form of the two assets, and the weapon-to-profile selection. Pure. |
| `Scripts/ow2ds/state.lua`, `poller.lua` | Event state machine and snapshot diffing. Pure. |
| `Scripts/ow2ds/breadcrumb.lua`, `stager.lua` | Crash attribution and denylist; stage timing. Pure with injected IO. |
| `Scripts/ow2ds/datafile.lua`, `settle.lua` | The `ow2ds_data.lua` loader and validator; the world-settling guard. Pure. |
| `tools/data-to-lua.py` | Converts the extracted CUE4Parse JSON into `ow2ds_data.lua` (Python 3, standard library). |
| `Scripts/ow2ds/game_settings.lua` | Which of the game's own controller toggles to follow, and the `set game.*` lines for them. Pure. |
| `Scripts/ow2ds/glyph_swap.lua`, `glyph_auto.lua` | Preconditions, already-swapped detection and restore plan for the icon swap; the retry schedule, the re-apply decision and the manual-restore suppression. Pure. |
| `Scripts/ow2ds/tabledump.lua`, `probe_logic.lua`, `settings.lua`, `log.lua`, `pipe.lua` | Report text, report paths and caps, config, logging, the pipe client. Pure. |
| `Scripts/ow2ds/game.lua` | The only reader of game objects, and the only writer: `game.set` (the icon swap) and `game.give` (the `dev_give` command). |
| `Scripts/ow2ds/give.lua` | The `ow2ds_give` console command: item short names, argument checks, and the decision to try. Built only with `dev_give` on. |
| `Scripts/ow2ds/glyphs.lua`, `probe.lua` | The icon swap; the read-only probe. |
| `Scripts/ow2ds/trace.lua`, `observe.lua` | The signal trace file (change-only, capped); observe mode's split snapshot and shadow state machine ("Recording a session"). Pure. |
| `lua/tests/replay.lua` | Replays a recorded trace through the decision code and prints what would have been sent. A tool for the Mac, not a test. |

## Access paths, with evidence

"Header" is the UE4SS SDK header dump. "Dump" is the live object dump from a gameplay session (run 5). Neither shows return types or const; the dump does show each function's parameters, and each function below has a `ReturnValue` and no other parameter.

**Weapon.** `IndianaPlayerController` (class found by `FindFirstOf`; dump: `IndianaPlayerController_BP_C`) → `Pawn` (header `AController`; dump `/Script/Engine.Controller:Pawn`) → `EquipmentComponent` (header `AIndianaCharacter`; dump confirmed; the pawn's `PlayerEquipment` subobject is a `PlayerEquipmentComponent`, a child of `EquipmentComponent`) → `EquippedWeapon` (header and dump `UEquipmentComponent`) → a `UWeapon`.

**Which trigger mode a weapon has.** The headers contain no property that holds an `EAdaptiveTriggerMode` on any weapon class. What they do contain: `UWeapon.PrimaryMode` (a `UWeaponMode*`; dump confirmed), and `UFireMode : URangedMode : UWeaponMode` with a `FireMode` property of type `EFireMode` (None 0, Automatic 1, Burst 2, Charge 3, SemiAutomatic 4, BurstCharge 5). The names of the five ranged values equal the names of five `EAdaptiveTriggerMode` values. The dump shows weapon mode objects of classes `FireMode_Handgun_C`, `FireMode_LongGun_C`, `FireMode_HeavyWeapon_C` (children of `FireMode_Base_C`, whose parent is `/Script/Arkansas.FireMode`) and, for melee weapons, `MeleeMode_Light_C` (a `UMeleeMode`). **The mapping from `EFireMode` and a melee mode object to `EAdaptiveTriggerMode` is an inference from those matching names, not something the headers state.** The mode's class chain is read, and `FireMode` is read only if the chain contains `FireMode`; a melee chain gives `Melee`.

**The weapon's name as the custom-table key.** `UItem.Name` is an `FLocString` (header `UItem`, dump confirmed; `OEIText.hpp`: `int32 StringTableID`, `int32 StringID`, `FName StringTableName`). `CustomWeaponTriggerProfiles` is keyed by `FLocString`. A key is the pair `<StringTableID>:<StringID>`, for example `2:4740`; the table name is not used because it reads as `None` at runtime. The weapon's `Name` is looked up in the custom table first, then its mode in the common table. That order is also an inference: the headers do not say how the PS5 subsystem chooses. Both the keys and a hit or miss are logged on the first sight of each weapon, so run 6 will show real keys.

**Which profile goes to which trigger.** `FWeaponTriggerProfiles { MainFireProfile; AlternativeFireProfile }`. Nothing in the headers says which physical trigger either is for. The mod sends `MainFireProfile` to the right trigger and `AlternativeFireProfile` to the left (primary and alternative fire). The `UWeapon` has `PrimaryMode` and `SecondaryMode`, which supports that reading, but it is not proven.

**Reload and holster.** Only functions: `UWeapon::IsReloading()` and `UWeapon::IsHolstered()` (header; dump shows each with only a `ReturnValue`). There is no reflected state; `UWeapon` has the delegates `StartReloadDelegate`, `StartHolsterDelegate` and others, but a delegate is not state. The mod calls the two getters.

**Death.** `AIndianaCharacter.HealthComponent` (header, dump) → `UHealthComponent::GetStateOfBeing()` (dump: enum `ReturnValue` only). `EStateOfBeing`: Healthy 0, GoingDown 1, Downed 2, Dying 3, Dead 4. The mod treats 2 and above as dead; that threshold is a choice. The player-death delegates (`OnCharacterDeath`, `OnDowned`) exist only as delegates.

**Pause. The game's own pause is not read.** The only reflected route found was `AWorldSettings.PauserPlayerState` (header `Engine.hpp`) on the `IndianaWorldSettings` objects, reached with `FindAllOf`, and that read crashed a level load in run 7. It was removed rather than guarded. A pause menu, an inventory and a map are therefore still not detected (gap 1 in `coverage.md` stays open for them); conversations and cutscenes are (next paragraph). Empty-magazine release is read as well (below).

**Pause and conversations (group `pause`, flag `pause`, default on; `pause_cinematic`, default on).** Both are plain `bool` properties on animation instances, reached from the pawn within one poll through the same reflection-checked `game.read` with a step id each. Conversation: `AIndianaPlayerCharacter.FPVMesh` (`Arkansas.hpp:9956`, dump 61098; step `pause.fpvmesh`) then `USkeletalMeshComponent.AnimScriptInstance` (`Engine.hpp:22819`, dump 5660; `pause.fpvanim`) then `UFPVAnimInstance.bIsInConversation`, `bIsInPlayerConversation`, `bIsInTerminalConversation` (`Arkansas.hpp:22208` to `22210`, dump 55526 to 55528; `pause.conv`, `pause.pconv`, `pause.tconv`). The dump holds the live instance (`ARK_P1P_AnimBP_C`, outered to the player's `FPVMesh`, line 472027; the blueprint class's super is `FPVAnimInstance`, line 227938). Cutscene: `ACharacter.Mesh` (`Engine.hpp:9066`, dump 17950; `pause.mesh`) then `AnimScriptInstance` (`pause.tpvanim`) then `UPlayerTPVAnimInstance.bIsInCinematicMode` (`Arkansas.hpp:33172`, dump 68402; `pause.cine`); the dump holds `ARK_PlayerCharacterTPV_AnimBP_C` under `CharacterMesh0` (line 471977). This one is not in the survey; I found it in the headers while looking for a cutscene signal, and it is its own flag. `bIsInConversation` is set through ordinary play on PC, about a second after each spawn (2026-12-12 logs, T37): it held both triggers off and the haptics paused for whole sessions, so it is still read and logged (`pause: none of the flags is set (bIsInConversation is set, not used)`) but no longer pauses. Any of the other three being true sets `snap.paused`; none readable leaves the last value. While paused the state machine releases both triggers, sends `haptics pause` (and `haptics resume` after) and freezes the light bar: a state that appears or ends meanwhile is applied when play resumes. A level load does not pause the haptics by itself. Unknown: whether the instance behind `AnimScriptInstance` is the `ARK_P1P_AnimBP_C` one (if not, the reads report "absent" and nothing happens), and whether a conversation keeps `bIsInConversation` true for its whole length.

**Rechamber (flag `rechamber`, default on; steps `weapon.rechamber.*`, `rechamber.state`).** 41 weapon classes cycle their action after each shot. `UWeapon::IsRechambering()` (`Arkansas.hpp:39748`; dump 74683 and 74684: a bool `ReturnValue` and nothing else; allowlisted in `names.lua`) is the signal. Which weapons to follow comes from the `PrimaryMode` the weapon group already holds, through four reflection-checked reads on `UFireMode`: `bRequiresReChamberOnFire` (`:22425`), `ReChamberTime` (`:22427`), `bUseAlternateADSRechamberTime` (`:22428`), `ADSRechamberTime` (`:22429`; dump 55210 to 55214). A weapon is followed only if it rechambers and its shortest cycle, the aimed one included when the game uses it, is at least 0.75 s (`rechamber.lua`). The cycle times in the weapon stats are 0.82 s (tactical rifle, 9 classes), 1.1 s (accurate sniper, 8), 1.8 s (damage sniper, 6), 0.5 s (pump shotgun, 7) and 0.066 s (Versatile pistol, 11). The 250 ms poll sees a cycle late and loses it late, so for 0.5 s the release would trail the shot and the click would come back after the weapon was ready, and 0.066 s is shorter than the poll: those 18 classes are left alone, the other 23 are followed. A followed weapon is polled every tick (one extra getter, four breadcrumbs), not once a rotation; the weapon group, which runs once a rotation, only decides whether to follow. While it cycles the fire trigger goes Off, the same cue as an empty magazine (guide T2) and a reload (T3: absence is the clearest "cannot fire" cue), and the click returns when the cycle ends. Holding the click instead was rejected: it is today's behaviour, and the finger meets a wall that does nothing. The aim trigger is unaffected. Unknown until played: the lag (up to one poll at each end), and whether a press during the cycle, which the game may buffer, then fires with no click. The better fix is in the DLL: the trigger program knows the press edge, so a `triggerfeel` field carrying the rechamber time (a protocol change, not made here) would hold the click for exactly that long, with no poll lag, and would cover the 0.5 s pump shotguns too.

**Charge ramp (gap 4): not built, and the survey's signal is the wrong one.** The survey proposed `UWeapon::GetBuildUpRatio()` (`Arkansas.hpp:39772`). Its name and the `UFireMode` build-up members (`bAllowBuildUp`, `bClearOverHeatOnUnequip`, `BuildUpDecayRate`, `bPreventFiringWhileCooling`, `MaxBuildUpSpell`, `:22490` to `:22499`) describe an overheat meter, and the getter is a `UWeapon` member beside `IsRechambering`, none of the extracted weapons sets `bAllowBuildUp`, and the charge members are separate (`ChargeDuration`, `ChargeFireThreshold`, `ChargeLevels`). The charge level is `UFireMode::GetChargeProgress()` (`Arkansas.hpp:22527`; dump 55335 and 55336: a float `ReturnValue` and no other parameter), a getter on the `PrimaryMode` object the weapon group already holds, so reading it would be safe. It is not read, because nothing could use it: the `triggerfeel` line carries the charge time (`charge_ms`) and the DLL plays the ramp itself, timed from the press, which is finer than a 250 ms poll could follow. Using the live level would need a new line, for example `triggerfeel <side> progress <0-1000>` that the trigger program takes as the ramp's position instead of its clock, which is a protocol and DLL change. Until then the ramp follows the press, not the weapon's actual charge (it differs if the game's charge pauses or decays).

**Poisoning and the med kit (flags `lightbar_poison` and `lightbar_medkit`, default on; read in the light bar group).** Two getters on objects reached from the pawn within the poll, each its own step. Poisoning: `AIndianaCharacter.HealthComponent` (step `lightbar.health`) then `UHealthComponent::GetNormalizedRadToxicity()` (`Arkansas.hpp:24348`; dump 57299 and 57300: a float `ReturnValue` and no other parameter; step `lightbar.rad`). Med kit: `AIndianaPlayerCharacter.MedKitComponent` (`Arkansas.hpp:9994`, dump 61140; step `lightbar.medkitcomp`) then `UMedKitComponent::GetCurrentToxicity()` (`:28912`; dump 64656 and 64657; step `lightbar.toxicity`). `signals.lua` turns the numbers into states: radiation shows `ZyraniumPoisoning` from 0.02 to below 0.005 (the thresholds are guesses; the value is normalised, 0 to 1 by its name), and a rise in the med kit's toxicity between two polls shows `MedKit` for 2.5 s (a dose raises it and it only drains slowly; the units are unknown, so any rise counts; a level change resets the baseline). The survey also proposed `GetStatusEffectStackCount`, which takes a class argument, so it is not a parameterless getter and is not used. The two states reach the light bar through the existing `lightbar_enter` and `lightbar_leave` events, so no protocol change. **Flash rate:** the game's data cycles the med kit rainbow every 0.2 s and the poisoning every 0.5 s; guide rule L8 allows three colour changes a second, so a cycle under 0.67 s is stretched to 0.67 s (`lightbar.limit_rate`), logged once per state. Only these two new states are limited. Time dilation (0.5 s, confirmed in play), the N-ray rainbow (0.5 s) and proximity (0.5 s) break the same rule and were left as they are; the IC should decide whether to limit them too (one call in `game.lua`). Whether the radiation value is the game's zyranium poisoning, and how often a med kit use is missed by a poll that runs every 1.25 s, only a play session can say.

**Blocking (flag `block_feel`, default off; steps `block.comp`, `block.flag`).** Gap 5a, optional. `AIndianaCharacter.BlockComponent` (`Arkansas.hpp:9722`, dump 57720; the live component is at dump 471620) then `UBlockComponent.bBlocking` (`:16883`, dump 48376), a plain bool, read in its own group appended to the rotation when the flag is on. The group is read for every weapon; the state machine applies the resistance only when the equipped weapon is melee (a new `melee` field on the equip event), as `trigger left feedback 2 2`: resistance from zone 2 at strength 2 of 8 (guide T9 gives melee 2 to 3). Off by default because the guide keeps the left trigger light (T10) and the IC has not asked for it. Unknown: whether `bBlocking` is true for the whole of a block, and for a perfect block; whether a ranged weapon's aim ever sets it (ignored: only melee uses it).

**Empty magazine.** `UWeapon::IsEmptyAndNeedsReload()` (header; the dump shows a bool `ReturnValue` and no other parameter) releases the fire (right) trigger only, per design guide rule 2, with its own step id `release.empty`. Whether it is true for melee weapons, which ignore ammo, is unknown.

**Trigger feel (flag `trigger_feel`, off by default).** With the flag on, the weapon group also reads four members of the same fire mode object, right after `FireMode` and only when that read succeeded: `ShotTime`, `BurstDuration`, `ChargeDuration` (floats) and `ShotsPerBurst` (uint8), all declared on `UFireMode` in `Arkansas.hpp` and listed as reflected properties in the run 5 dump. Each goes through `game.read` (reflection-checked, one breadcrumb per member: `weapon.feel.ShotTime` and so on). `BurstShotTimes` (a `TArray<float>` on the same class) is not read: how UE4SS exposes that array is untested. They become one `triggerfeel right <mode> <interval_ms> <count> <charge_ms>` line per weapon, sent when the weapon or its values change and not held back by reload or pause (the right trigger's own `off` makes the DLL yield). Times are taken as seconds, which is a reading of the names; anything outside 0 to 5 s (30 s for a charge) counts as unknown and the DLL uses its default. A burst's interval is `BurstDuration / ShotsPerBurst`, else `ShotTime`. Melee sends `melee` and reads nothing. A member whose read fails keeps the value last read for the same weapon (by full name), so one failed read does not change the line. With `ow2ds_feel.lua` beside `config.lua` (written by `tools/trigger-feel.py`; read once at the data stage, evaluated with no globals, checked, logged and ignored if invalid), the weapon's entry is found by the same display-name key as the custom trigger profiles, and its six per-weapon numbers are added to the line; timing the read could not get comes from the table. When the game has its own custom profile for the weapon, the line's break numbers are 0, so the game's break stands. No new game member is read for this.

**Loading and level transitions.** No reflected state found. When no player controller can be found (a loading screen) the mod sees no weapon and releases the triggers, which is the only signal it has for this.

**Light bar.** `UArkansasLightBarData` has `DefaultColour`, `DamageLightBarData`, `LightBarStates`; the soft pointer to it is `ULightBarSettings.LightBarDataAsset` (on `/Script/ArkansasLightBar.Default__LightBarSettings`; dump confirmed; it is not on the subsystem). Signals:

| State | Path | Status |
|---|---|---|
| Default colour | `DefaultColour` of the loaded asset | Implemented: sent as `lightbar resting r g b`, which the DLL shows when no state is active unless the player chose `[lightbar] resting = custom` in `ow2ds.ini` (`default_lightbar` in config overrides it) |
| `TacticleTimeDilation` | `AIndianaPlayerCharacter.TacticalTimeDilationComponent` (header, dump) → `UTacticalTimeDilationComponent::IsTTDActive()` | Implemented |
| `NRayScanner` | `UEquipmentComponent::IsUsingNRayScanner()` | Implemented |
| `ShieldProjector` | `UEquipmentComponent::IsGadgetActivated()` while `EquippedGadget`'s class chain contains `Gadget_Shield` (`UGadget_Shield_C`) and the scanner is not active | Implemented; the class-name test is an inference |
| `MedKit` | the delegate `UEquipmentComponent.OnMedKitUsedDelegate`; and, polled, `UMedKitComponent.GetCurrentToxicity()` | **Inferred** (T33, flag `lightbar_medkit`, default on): a rise in the toxicity between two polls shows the state for 2.5 s. Not yet played |
| `ZyraniumPoisoning` | the delegate `AIndianaCharacter.OnHazardOccupancyChange (Character, bInside, EZyraniumType)`; and, polled, `UHealthComponent.GetNormalizedRadToxicity()` | **Inferred** (T33, flag `lightbar_poison`, default on): shown from 2 percent radiation exposure to below 0.5 percent. That this is the quantity behind the game's state is a guess. Not yet played |
| `ZyraniumProximity` | the same delegate | **Not implemented**: delegate only |
| Damage (`DamageLightBarData`) | only `FIndianaCharacterOnCauseDamage` / `OnPlayerTakeDamage(const FCauseDamageInfo&)` | **Not implemented**: delegate only |

When states overlap the higher shows; the order (poisoning, proximity, med kit, time dilation, N-ray, shield) follows the design guide's section 4c, except that N-ray sits above the shield, not below; it is not the game's. (The med kit moved above time dilation in T33 so that its brief state shows.)

**Icons.** `UGlobalUIData` (header; dump: one instance, `/Game/UI/GlobalUIData.GlobalUIData`, found with `StaticFindObject`, no scanning) has `PCMouseData`, `XboxControllerData`, `SonyControllerData`, each a `UIndianaUIControllerIconsData*` (an `ObjectProperty`; dump confirmed). The three icon assets are loaded on PC: `/Game/UI/ControllerIcons/PCMouseIcons`, `XboxOneControllerIcons`, `SonyControllerIcons`.

**The game's own toggles** (stage (f), off by default). `IndianaGameUserSettings` (header `Arkansas.hpp` :25134; dump: one live object, `/Engine/Transient.IndianaGameUserSettings_2147482548`) found with `FindAllOf`, skipping the default object, then its `bool` members `bControllerRumbleEnabled`, `bControllerAdaptiveTriggersEnabled`, `bControllerLightBarEnabled` (header :25156, :25147, :25148; dump: `BoolProperty` at 0x330, 0x268, 0x280). Read as properties; the getters are not called. Which values are sent, and why the first reading is not: [settings-integration.md](settings-integration.md).

**Trigger and light bar assets.** `UAdaptiveTriggerSettings.AdaptiveTriggerData` and `ULightBarSettings.LightBarDataAsset` are `TSoftObjectPtr`s on the class default objects, and both read nil on PC (run 6). The assets are `/Game/Blueprints/Player/ForceFeedback/AdaptiveTriggers/AdaptiveTriggerProfiles` and `/ArkansasDualSenseFeatures/ArkansasLightBar_DA`. `LoadAsset` was called with those paths in run 7 and the class search still found nothing 77 seconds later, so the mod now reads the data from a file extracted from the game's archives instead. `FAdaptiveTriggerProfile` (`D11AdaptiveTriggers.hpp`, and the extracted asset): `ProfileType` (None 0, SlopeFeedback 1, Feedback 2, Vibration 3, Weapon 4, MultiPositionFeedback 5, MultiPositionVibration 6), int32 positions, strengths, amplitude and frequency, `MultiPosFBStrengths` and `MultiPosVibeAmplitudes` as **fixed arrays of ten** (one value per zone; the extracted asset has them as `Name`, `Name[1]` .. `Name[9]`, each `{ Value = n }`), `MultiPosVibeFrequency`, `Priority`. There is no enable flag in the struct. What the extracted data says: every ranged mode's `MainFireProfile` is type `Weapon` with start 4, end 6, strength 4; Melee's is `Feedback` position 4, strength 2; the one custom weapon is `Weapon` 4, 6, 8; every `AlternativeFireProfile` is `None` (so the left trigger stays off). The profiles also carry vibration fields that the `Weapon` type does not use; the mod emits only what `ProfileType` says.

## Access audit

Hazard: anything reached through `FindAllOf` or `FindFirstOf` on a world-owned class can be an object being torn down during a level load. `IsValid()` did not save run 7. What the mod does about it, and what is left:

- **Removed:** the pause read and the `FindAllOf` of `IndianaWorldSettings`. Nothing calls `FindAllOf` on a world-owned class any more (a test checks it). `FindAllOf` remains only for the two asset classes, and only when `load_assets_in_game` is on and no valid data file exists; assets are not world-owned.
- **Settle guard (`settle.lua`, `settle_seconds`, default 5):** each poll finds the player controller and reads its full name, and that is all. When the controller is missing, or its full name differs from the previous poll's, nothing else is read until the same controller has been seen for `settle_seconds`, and the triggers are held released through the game's own level-transition reason. A test checks that during the wait only the controller's `IsValid` and `GetFullName` are touched.
- **Everything else is reached from the controller downward within one poll**, with no handle kept between polls: `Pawn`, `EquipmentComponent`, `HealthComponent`, `TacticalTimeDilationComponent`, `EquippedWeapon`, `EquippedGadget`, the weapon's `Name`, `PrimaryMode`, `FireMode` (and, with `trigger_feel`, `ShotTime`, `ShotsPerBurst`, `BurstDuration`, `ChargeDuration` on the same object), and the six getters. They are safe from the hazard only while the controller is the same settled object: they are owned by the pawn, which dies with the level.
- **Remaining exposure.** (1) `FindFirstOf("IndianaPlayerController")` itself, and `GetFullName` on its result, run every poll including the poll in which a load begins; a controller that is being destroyed could still be returned once. Nothing in the API shows a load starting before the controller changes. (2) A load that starts and finishes between two polls (250 ms) cannot be seen except through the changed name. (3) The pawn's children, read after the settle period, are safe unless the pawn changes without the controller changing (a respawn); a different pawn is read fresh next poll, but the one poll in which the old pawn is being destroyed is not guarded.
- **Not world-owned, so not subject to this:** the game's user settings object (stage (f) still reads it only once the world has settled, every 2 seconds), the settings default objects, the data assets, the enums and classes (`StaticFindObject` by path), and `/Game/UI/GlobalUIData.GlobalUIData` for the icon swap. The swap runs only after the world has settled and 25 seconds in.

## The data file `ow2ds_data.lua`

The first source of trigger and light bar data. It lives beside `config.lua` and is made on the player's machine by `tools/data-to-lua.py` from the two assets extracted from the game's archives (the extractor, using CUE4Parse, is separate). It is the player's own data from their own copy of the game and is never committed (`lua/.gitignore` lists it). If it exists and validates, the data stage uses it and never calls `LoadAsset` or touches the asset classes. If it is missing or invalid, the log says so (an invalid one with the path of each bad field, the first ten) and, only if `load_assets_in_game = true`, the mod tries the running game as before. With neither, a warning says no trigger lines or light bar states will be sent.

The file is Lua source evaluated with no globals (it cannot call anything) and returns:

```lua
return {
  format = 1,                                  -- required
  triggers = {                                 -- optional section
    common = {                                 -- keys are EAdaptiveTriggerMode numbers (0-7)
      [5] = { MainFireProfile = P, AlternativeFireProfile = P },   -- 5 is SemiAutomatic; either profile may be absent
    },
    custom = {                                 -- a list; matched on the pair of numbers below
      { StringTableID = 2, StringID = 4754, MainFireProfile = P, AlternativeFireProfile = P },
    },
  },
  lightbar = {                                 -- optional section
    DefaultColour = { R = 0, G = 0, B = 0 },   -- optional; absent means "not specified"
    LightBarStates = { [1] = S },              -- keys are ELightBarStateName numbers (0-5)
    DamageLightBarData = { [3] = C },          -- keys are EIndianaDamageType numbers
  },
}
```

- **P (a profile)** uses the game's field names: `ProfileType` (EAdaptiveTriggerProfileType number 0-6, required), integers `SlopeStartPos`, `SlopeEndPos`, `SlopeStartStrength`, `SlopeEndStrength`, `FeedbackPosition`, `FeedbackStrength`, `WeaponStartPos`, `WeaponEndPos`, `WeaponStrength`, `VibrationPosition`, `VibrationAmplitude`, `VibrationFrequency`, `MultiPosVibeFrequency`, `Priority`, and `MultiPosFBStrengths` and `MultiPosVibeAmplitudes` as lists of exactly ten integers (zone 1 to 10; each element may also be `{ Value = n }`). A missing integer means 0 to the converter, which writes every field; a profile that reaches a protocol line is clamped into the protocol's ranges by `profile.lua`.
- **S (a light bar state):** `PresentationEffect` (ELightBarEffectType number 0-2), `BaseColour` and `SecondaryColour` as C (optional), `ColorCycleDuration` as seconds (a number, 0 or more).
- **C (a colour):** `{ R = 0-255, G = 0-255, B = 0-255 }`, integers.
- **Custom weapons are keyed on the pair `StringTableID`, `StringID`, and nothing else.** At runtime the weapon's `Name` reads `StringTableName` as `None` while the two numbers are real (run 6), so the table name is not stored and not compared. The key shown in the log is `<StringTableID>:<StringID>`, for example `2:4740`.
- A file may carry only one of `triggers` and `lightbar`. Validation reports each problem with its path (for example `triggers.common[5].MainFireProfile.ProfileType: must be an EAdaptiveTriggerProfileType number (0-6), got 99`) and an invalid file is not used.

`tools/data-to-lua.py --triggers AdaptiveTriggerProfiles.json --lightbar ArkansasLightBar_DA.json -o ow2ds_data.lua` converts CUE4Parse's JSON (an array of one export with `Type`, `Name`, `Properties`; maps as arrays of `{ Key, Value }`; enums as `EAdaptiveTriggerMode::Burst`; colours as `{ R, G, B, A, Hex }`; fixed arrays as `Name`, `Name[1]` .. `Name[9]`). It also accepts enum names without the prefix or as numbers, maps as objects, zone lists, hex-only colours, and an `{ "Properties": ... }` wrapper, and stops with a message naming the field it could not read. Tests: `python3 -m unittest discover -s tools/tests`.

## Staging and flags

`config.lua` has `data`, `triggers`, `trigger_feel` (default false; part of stage b) and `beam_continuous` (default true; inside `trigger_feel`), `release`, `lightbar`, `pause`, `pause_cinematic`, `rechamber`, `lightbar_poison` and `lightbar_medkit` (default true), `block_feel` (default false), `glyphs`, `game_settings` (default false), `probe`, `dev_give` (default false; the console command `ow2ds_give`, see "Giving items"), `load_assets_in_game` (default false) and `settle_seconds` (default 5). At 5, 10, 15, 20 and 25 seconds after start the stages activate: (a) read the data file and write `ow2ds_data_<n>.txt` (and, if `load_assets_in_game`, load the assets); (b) read the weapon and send trigger lines; (c) release both triggers when reloading, holstered, dead, or with no settled player, and the fire trigger when the magazine is empty; (d) light bar; (e) the icon swap, which has no delay and no wait for the probe: it runs from the first poll (see The icon swap); (f) at 25 seconds, the game's own toggles, read every 2 seconds. The controller is watched from 5 seconds, so the world has settled by the time stage (b) starts. The triggers are scaled and capped by the DLL.

## The icon swap

Preconditions, all checked, each failure logged with which one: the holder is valid; both properties are reflected members of the class; both are `ObjectProperty` (a soft reference stops the run and logs what the value looks like); both values are real, valid objects with a readable path, of the same class, and not already the same object. The write sets `XboxControllerData` to the object `SonyControllerData` holds, reads it back, and logs before and after paths. The original is remembered so a second run says "swapped by this mod already", and F7 restores it (and swaps again on a second press) only if the holder and the original icon data are found again by path and valid. Widgets already built keep the icons they resolved, so prompts may update only for newly created widgets.

**What the play session of 2026-12-11 confirmed.** The swap works: the log showed the write and its read-back, and prompts in the game world showed PlayStation icons. Menus still showed Xbox icons. The likely reason (an inference, not observed) is timing: the swap ran 5 s after the probe report, which ran 20 s after gameplay began, so menu widgets built earlier had already resolved their icons from the Xbox data.

**Timing now (ticket T27).** `GlobalUIData` and the two icon data assets are not owned by a level (the object dump has them at the main menu), so the swap no longer waits for the player, the probe or a stage delay. From the first poll (250 ms after the mod starts) `glyphs.auto_tick` looks the holder up by path, quietly (no report file per attempt), and swaps the moment every precondition in `glyph_swap.lua` holds. Schedule (`glyph_auto.lua`): every poll for the first 60 s, then every 3 s without end, until the swap has landed. The `glyphs` flag in `config.lua` is still the on/off switch. The log says once `glyphs: swap in place N s after mod start`; compare it with the log time of the first menu to see whether it won.

**Keeping it in place.** Once in place, a read-only check runs every 5 s and at once after a level change (the main loop notices a changed player controller). If the property is back on the Xbox data, the swap is applied again under the same preconditions, with the same limit of three writes in all (a loop guard; if the game reverts the data on every level, raise it). The check does not wait for the settle period. Why that should be safe (an inference, not tested in the game): the settle guard exists because player-owned objects are torn down during a level load, whereas the holder is a data asset under `/Game/UI/`, looked up fresh by path each time and never kept across polls, and the access is still logged to the breadcrumb first and skipped if on the denylist.

**F7.** A manual restore suppresses all automatic swapping (also the re-check) until F7 swaps again or the game restarts.

The small report `ow2ds_glyphs_<n>.txt` is written only when a swap or restore is attempted; it is flushed after every line and holds the "about to write" line before the write, so a crash leaves the intent on disk.

**Possible second icon source (found by reading, not acted on).** In `Arkansas.hpp`, `UKeyBindsMenuWidget` (line 27671) shows a controller layout picture chosen on its own: soft textures `XBGamepadTexture`, `PSGamepadTexture`, `GPGamepadTexture` (27673-27675), `CurrentGamepadTexture` and `CurrentGamepadImage` (27833-27834), `SelectedLayout` (27829), `GamePadLayoutOptions` (27720), `ToggleGamepadBindingDisplay`. The assets `T_UI_Settings_ControllerMappings_PS5` and `_Xbox` exist in the dump. `UKeybindDialogBoxWidget` (27849) has `XboxButtonReplacement` and `Ps5ButtonReplacement` text (27859-27860). The enum `EGamepadIconType { XBOX, PS5 }` (`Arkansas_enums.hpp:2697`) and the integer setting `/Game/UI/Menus/SettingsMenu/Subsystem/UISettings/GamepadGlyphSet` (the `HotkeyIcons` user setting) probably choose among these; nothing in the headers ties them to `GlobalUIData`, so the swap will not change them. `UIndianaGlobals` (25610) holds the same `GlobalUIData` object, not another icon source. Unverified which of these the menus read.

**The mod's only game writes** are the swap and its restore, both `game.set` on the property `XboxControllerData`. `game.set` refuses any other property name, an invalid object, a default object, a class that cannot be reflected, a property that is not a reflected `ObjectProperty`, and a value that is not a valid object. A test checks the source for exactly one assignment to a game object.

## Giving items (`dev_give`)

A developer command for putting test items (a tactical rifle, a med kit) into the inventory of a save that does not have them, to try the trigger and light bar features. **Off by default** (`dev_give = false` in `config.lua`). With it off nothing is registered, `give.lua` is not loaded and the item library is never looked up.

**This changes the save.** The item stays in the inventory when the game saves. Use a separate save (copy the save slot, or start a throwaway character) and do not carry it into a real playthrough. There is no un-give command; to undo it, drop or sell the item in the inventory, or load a save from before. Turning `dev_give` off removes the command but does not remove items already given.

### Use

Set `dev_give = true`, start the game, wait until you are in the world (the log shows `stage active` lines and the settle period of 5 s has passed). Open the UE4SS console (ConsoleEnabler and ConsoleCommands are already enabled on the IC's install) and type:

```text
ow2ds_give tactical_rifle
ow2ds_give inhaler 5
ow2ds_give list
```

| Name | Item |
|---|---|
| `tactical_rifle` | `Weapon_MR_Tactical_BASE_C`, the tactical marksman rifle |
| `sniper` | `Weapon_SR_Accurate_BASE_C`, semi-automatic sniper |
| `shotgun` | `Weapon_SG_Pump_BASE_C`, pump shotgun |
| `smg` | `Weapon_SMG_WildSpray_BASE_C` |
| `charge` | `Weapon_PI_Goo_BASE_C`, goo pistol (fire mode `Charge`) |
| `charge_rifle` | `Weapon_MR_Standard_BASE_C`, standard marksman rifle (fire mode `Charge`) |
| `inhaler` | `InhalerCharge_Crafting_C`, an inhaler charge (a `UInhalerChargeItem`, the player's med kit resource) |

The count is a whole number from 1 to 99 (default 1). Unknown names and bad counts are refused with a message on the console. The result of each give (one line each, `give: <name> x<count>: ok` or `failed (<reason>)` or `refused (<reason>)`) is in the mod log, not on the console, because the work runs later on the game thread.

### How it works

`UScripts::GiveItemToPlayer(TSubclassOf<UItem> Item, int32 Count)` (`Arkansas.hpp` 35568; dump line 71203, a reflected `Function` with a `ClassProperty Item` and an `IntProperty Count`), called on the library's default object `/Script/Arkansas.Default__Scripts` (dump 160310). Chosen over the two inventory-component candidates because it needs no inventory component: `UInventoryComponent::GiveItemToPlayer` is a member of whichever component it is called on (the player's, a corpse's, a container's), so using it would first need a read to find the player's component, which is one more guarded access that can go wrong. `AddItemDebug(FName, uint32)` was rejected because what the `FName` names (an asset name, a class name, a row key) is not in the headers or the dump. The script-library function takes the class itself, so nothing is guessed about names.

The path, in order: the console handler returns at once and posts the work to the game thread (`ExecuteInGameThread`; if that is missing the command is not registered). On the game thread `give.lua` checks the settle guard (`world_ready`) again, finds the player controller and reads `Pawn` through `game.read` (breadcrumb `give.pawn`), then calls `game.give`, which has its own steps: `give.cdo` (the library object), `give.class` (the item class), `give.load` (only if the class is not yet loaded), and `give.call` (the one call). Every object is checked with `is_real` and `IsValid`; the library's reflected function list must contain `GiveItemToPlayer`; the item path must come from the allowlist in `give.lua` and look like a blueprint class path; the library object must be a `Default__Scripts` object. A step that killed a previous run is on the denylist and is skipped, like every other step. Nothing calls it automatically.

### Which "med kit" the light bar's `MedKit` state means

Evidence points at the player's own inhaler, not Inez's thrown med kit; moderate confidence (about 75%), no direct proof, because no header or asset links the light bar state to a trigger. For the player: `AIndianaPlayerCharacter::MedKitComponent` (`UMedKitComponent`, `Arkansas.hpp` 9994, 28870) holds the dose animations (`SingleDoseMontage`, `DoubleDoseMontage`), the toxicity meter and `PercentToHealCompanions`; `UEquipmentComponent` has `OnMedKitUsedDelegate` and `MedKitConsumableSlots`; the stats `MedKitHealAmount_Stat` and `MedKitDrugDuration_Stat` and the UI `MedInhaler` assets all say "med kit" for the inhaler. For Inez: the throwable is `Projectile_Medkit_Inez`, `Medkit_Inez_Throwable` and `BP_Inez_MedKit`, with its own stat `MedKitCompanionHealAmount_Stat`; it is a companion ability, and the light bar belongs to the player's controller. The `MedKit` state is a fast rainbow (`ColorCycleDuration` 0.2 s), which fits a short "dose taken" cue. The mod already shows it from a rise in `GetCurrentToxicity` (T33), which is the player's inhaler. To test it, `ow2ds_give inhaler 5` and use the inhaler.

### Risks and what is not verified

- **Not run in the game.** The tests use fakes. Whether `GiveItemToPlayer` on `Default__Scripts` behaves when called from Lua is unverified: the dump shows the function is reflected, not what it does with no world-context parameter (it presumably finds the player's inventory itself, as quest scripts call it with only an item and a count).
- **Passing a class from Lua.** The class object is passed as the `TSubclassOf` argument. This is how UE4SS passes class parameters, but it has not been tried with this game.
- **Loading.** A class is looked up with `StaticFindObject`. The tactical rifle was loaded in the run 5 dump; the sniper, shotgun, SMG and the goo pistol were not (they appear in the pak index only). If a class is not loaded the mod tries `LoadAsset(path)` once, then looks again. `LoadAsset` did not work for the two data assets (run 7), so this may refuse with `class not loaded`; the fix is to equip or find one such weapon first (loading its class), or to add a different load path in a later task.
- **Console arguments.** The handler expects `Parameters` to hold the arguments after the command word, and also accepts the command word itself as the first entry. Unverified against this UE4SS build.
- **The `inhaler` item.** `InhalerCharge_Crafting` is the only non-test inhaler charge class in the dump that is not Inez's experimental one; that it is the charge the game's inhaler consumes is a guess from the header (`UInhalerChargeItem`, `ChargeAmount`) and the path.
- **Weight, slots and quest flags.** The item arrives through the same function quest scripts use, so it should behave like a normal pickup; whether the notification and pickup sound play is unknown.
- **If the game dies in a step**, the next start names the step in the log (`give.cdo`, `give.class`, `give.load`, `give.call`) and denies it. Delete `ow2ds_denylist.txt` to re-enable it. Do not use the command on a save you care about until it has run once on a separate save.

## Recording a session

One launch should answer as many questions as possible, so the mod can record every value it reads and replay that recording on the Mac. Nothing here reads the game more than the features that are on already do.

**Turn it on.** In `config.lua` set `trace = true`. Each launch writes `ow2ds_trace_<n>.txt` beside the other reports (the folder above `Scripts`), numbered like the probe reports. `UE4SS.log` names the file (`trace: writing ...`).

**What is in it.** Every result that goes through the mod's one access point (`game.lua`, `acc`: property reads, zero-parameter getters, object lookups, full names and class chains) is written when it changes, by breadcrumb step id and member. Each line is tab-separated: wall time with milliseconds, seconds since start, the kind, then its fields:

| Kind | Fields | Meaning |
|---|---|---|
| `V` | step id, member, old value (`-` the first time), new value | A read whose result changed. Numbers, bools and text as read; a failed read as `nil (absent)` and so on; an object as its class and short name (only after the same validity check every read makes; nothing behind it is read), a list of objects only counted; a struct as its fields; a step the denylist blocks as `DENIED`. |
| `MARK` | number | The marker key was pressed. |
| `WOULD` | `observe`, message | What a feature in observe mode would have done (below). |
| `DROPPED` | count, why | Lines over the cap of 200 a second were dropped. A dropped change is written the next time the value is read. A burst at the very end of a launch is not reported. |
| `STOP` | why | The file reached about 8 MB (the count ignores Windows line endings, so the file can be a little larger). Nothing more is written this launch. |

Text is cut at 600 characters, and numbers keep nine significant digits. The file is written a line at a time. If a write fails, the trace turns itself off for the rest of the launch and logs nothing.

**Marking a moment.** With the trace on, press F6 (`trace_mark_key`; F7, F8, U and J are taken) to write `MARK 1`, `MARK 2` and so on, for example as a conversation starts. The key only counts the press; the next poll writes the line, and the log says `trace: MARK <n>`.

**Observe mode.** `pause`, `rechamber`, `lightbar_poison` and `lightbar_medkit` also take `"observe"`. The feature makes all its reads, so they are in the trace, but nothing it decides is sent to the DLL. A shadow copy of the state machine, fed the whole snapshot, logs at info what would have happened: `observe: hold starts: pause`, `observe: light bar state enters: MedKit`, `observe: would send: trigger right off`. `true` and `false` mean what they always did. Use observe for any read that has not been proven in play.

**Replaying on the Mac.** Copy the trace off the PC (it is game data: never commit it) and run:

```bash
cd lua && lua tests/replay.lua /path/to/ow2ds_trace_1.txt
```

The replay feeds the recorded pause flags, rechamber state, radiation and med kit readings through the mod's own decision code: `game.pause_decision`, `signals.lua`, the poller and the state machine. It prints each hold, light bar state and line that would have been sent, with its wall time, plus the marks and the recorded `WOULD` lines. Add `--cinematic` to count the cutscene flag, as `pause_cinematic` does. Add `--data <ow2ds_data.lua>` for the real light bar colours.

The weapon is a stand-in: any recorded weapon arms `weapon 4 6 6`. The med kit hold is checked only when a line arrives, so with no lines its end shows late. Where the live mod lets a pause go after a few unreadable polls, or at once when the player is gone, the replay lets it go at the first such read. A poisoning reading that stays unreadable is not replayed, and light bar cycles are not stretched to the flash-rate limit. The game's own decision of what to read, such as the weapon group choosing to follow a rechamber, is in the trace only as the reads it made.

## Run the tests

```
cd lua && for t in tests/test_*.lua; do lua "$t" || exit 1; done
```

## What the tests verify

Plain `lua`, with stubs and fake objects:

- The header's enum numbers; every profile type to its protocol line, clamping, the ten multi-position zones in order (and a single value or a short list is no effect), every `off` outcome; light bar lines from `FColor`; weapon-to-profile selection (custom entry by the `StringTableID`:`StringID` pair first, then the mode; numeric enum keys), and the log text explaining why nothing matched; the data file loader (a good file, every kind of mistake reported with its field path, evaluation with no globals, sections independent); conversion of assets into plain tables; the settle guard; the empty-magazine release of the fire trigger only.
- The state machine and poller: equip, unequip, reload, holster, pause, death, level change, light bar priority and default colour, duplicate suppression, replay after reconnect.
- The breadcrumb: written before each step, cleared to idle, rewritten in place at a fixed width, a previous crash logged at error level, that step denied for the run and persisted on the denylist, and skipped without running. The write count per step. The stager's order and a failed stage.
- `game.lua` against fake objects: each polling group returns the right values and writes a breadcrumb before every step; a property the class does not declare is never indexed; a class that cannot be reflected is not read; the placeholder is absent; only allowlisted functions that the class declares are called; a denied step is skipped while its neighbours run; no handle survives a poll; the data load reads each asset once and the asset objects are not touched again, retries only every 30 seconds, gives up after ten attempts.
- The game's toggles: the first reading is a baseline and sends nothing; a change is followed both ways; unreadable values are skipped; the followed values are replayed after a reconnect; the default object is skipped; a member the class does not declare is not read; a denied step is skipped; nothing is written; with the flag off the settings object is never looked up.
- The probe's settings section against fakes: the list's rows with 110, 209 and 210 marked, the hidden tags, the open menu's row counts and its runtime list, the rows missing from it called out, nothing written.
- The icon swap: each failed precondition writes nothing and says which; flush before write; restore; F7; re-check and the three-write cap; `game.set` refusals; one assignment in the whole source.
- `main.lua` under stubbed UE4SS (all nil, all raising, no `LoopAsync`) does not raise and stays quiet; a crash left in the breadcrumb is attributed at start-up; stages activate in order; with a fake player and a data file a weapon's profiles reach the right and left triggers and a reload or an empty magazine releases them; a changed controller holds the triggers released for the settle period and nothing but the controller's validity and name is read meanwhile; `LoadAsset` is never called when a valid file exists or the flag is off, and is called when the flag is on and there is no file; the swap follows the probe report by about five seconds.
- Every protocol line emitted is checked by `tests/helper.lua`, a validator of the protocol table.

## What is still unverified

From the headers and dump but never run:

- That the mod's reads and function calls work through UE4SS Lua: an `EnumProperty` read as a number, a `StructProperty` (`Name`, the profile structs) read field by field, the `TMap:ForEach` conversion of both assets, a null `ObjectProperty` reading as nil or an invalid object, `IsValid` on all of these, the soft pointer's Lua form (several readings are tried and the one that worked is logged), `LoadAsset` accepting that path, the getters returning booleans and an enum number.
- The inferences above: `EFireMode` and melee mode to `EAdaptiveTriggerMode`; custom table first then common; `MainFireProfile` right and `AlternativeFireProfile` left; Downed or worse meaning dead; the shield gadget's class name.
- Whether swapping `XboxControllerData` changes the prompts, and when widgets pick it up.
- `os.clock` as the pipe's retry clock; opening the pipe with `io.open(path, "w")` (worked in run 1); the DLL tolerating the 2-second `hello 1` keepalive.
- `IsEmptyAndNeedsReload()` on a melee weapon (it may read true, which would release the right trigger for melee); the mod does not special-case it.
- The game's own pause, menus and inventory release nothing (see "Pause. The game's own pause is not read."). Proximity and damage light bar states are still not read; poisoning and the med kit are inferred (see "Poisoning and the med kit").
- Whether the profiles' unused vibration fields mean the PS5 code switches effect type on attack: not acted on.
- With `trigger_feel` on: that the four fire mode floats and the byte read as Lua numbers, that the times are seconds, and that `ShotTime` is the time between rounds. None has been read in game.
- The custom-table match uses weapon names read in game (run 6: `2:4740`, `2:8372`, `2:8365`) against the single custom entry in the extracted data (`2:4754`), which none of those three weapons matched, so the common table is what applied.

## UE4SS APIs, against docs.ue4ss.com

Confirmed from the docs: `LoadAsset(path)` (one string; game thread only; return value undocumented, so the mod looks the asset up with `FindAllOf` afterwards); both `RegisterKeyBind` overloads (`Key.F8` and `Key.F7` are not listed on the page, so the mod checks they exist); `UEnum:ForEachName(function(name, value))`; `UStruct:GetSuperStruct()`, `ForEachProperty(function(property))`, `ForEachFunction(function(function))`; `UObject:GetFullName/GetFName/GetClass`, property access by name; `TArray:ForEach`, `TMap:ForEach(function(key, value))` with `:get()`; `Property:GetFullName/GetFName`; `LoopAsync(ms, cb)` (return `true` stops; the thread is undocumented, so each poll hops to the game thread with `ExecuteInGameThread`).

Not confirmed from the docs: `IsValid`, `FindFirstOf`, `FindAllOf`, `StaticFindObject` (all worked in earlier runs), `ExecuteInGameThread`, and whether `RegisterKeyBind` callbacks run on the game thread.

## The probe

Set `probe = true` (or run the installer with `-Probe`). Reports are numbered and never overwrite: `ow2ds_probe.txt`, `ow2ds_probe_2.txt`, ... beside the mod, or beside `probe_path`. Press F8 in game, or wait: one report is written 20 seconds after the player controller appears. A run is read-only, goes through the same breadcrumbed steps (the settings menu's nested row lists are each walked as one step; see [settings-integration.md](settings-integration.md)), stops at 15 seconds or 2 MB and says so. It lists: the enums with names and values; the members of the header classes it relies on; both data assets as read into plain tables; a live trace of every step of the release, weapon and light bar groups with what each returned (including the weapon's name key, mode class chain and `FireMode` value); the settings menu (the asset row list walked to every item, with the PS5 rows 110, 209 and 210 marked; the settings subsystem's hidden tags; and, if the menu is open, the menu widget's row counts and its own runtime list: see [settings-integration.md](settings-integration.md), Level B); and the icon holder's properties and decision. There are no scans of the object array and no keyword searches.

What to send back: every `ow2ds_probe*.txt`, `ow2ds_data_*.txt`, `ow2ds_glyphs_*.txt`, `ow2ds_breadcrumb.txt` and `ow2ds_denylist.txt` if present, the UE4SS log, and the DLL log. Take one report at the main menu, one with a weapon out, one while reloading, and one with Options > Controls open.
