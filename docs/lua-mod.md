# The Lua mod

`lua/OW2DualSense/` is a UE4SS Lua mod (RE-UE4SS, Lua 5.4; run 1 used build v4.0.0-40). It reads the game's PS5 data, follows the player's weapon and status, and writes protocol lines (see "The pipe protocol" in `architecture.md`) to `\\.\pipe\ow2ds`.

Where it stands after run 1: the DLL found the DualSense and the mod's pipe client connected, but the game's trigger and light bar subsystems do not exist on PC and their data assets are not loaded. The mod now loads the data itself and dumps it. It sends no trigger effect until a weapon's real data can be read, and its only game write is the optional glyph swap described below.

## Layout

| File | Role |
|---|---|
| `Scripts/main.lua` | Entry point. Wiring only; the whole of it runs under `pcall`. |
| `Scripts/config.lua` | The user's settings. Invalid values fall back to defaults. |
| `Scripts/ow2ds/profile.lua` | Game trigger profile table to a `trigger` line, with clamping. Pure. |
| `Scripts/ow2ds/fallback.lua` | Built-in effect per `EAdaptiveTriggerMode`, used only when the weapon exposes a mode. Pure. |
| `Scripts/ow2ds/lightbar.lua` | Light bar state to a `lightbar` line. Pure. |
| `Scripts/ow2ds/state.lua`, `poller.lua` | Event state machine and snapshot diffing. Pure. |
| `Scripts/ow2ds/settings.lua`, `log.lua` | Config validation, logging. Pure. |
| `Scripts/ow2ds/probe_logic.lua` | Name matching, numbered report paths, size and time caps, the auto-run timer. Pure. |
| `Scripts/ow2ds/pipe.lua` | Lazy pipe client, retry at most once a second, never raises. `io` and the clock are injected. |
| `Scripts/ow2ds/names.lua` | Every game-side name the mod uses, split into `recon` (seen in run 1) and `guess`. |
| `Scripts/ow2ds/game.lua` | Reads the game: the property check, data asset loading, the snapshot. |
| `Scripts/ow2ds/dump.lua`, `probe.lua` | The read-only probe. |
| `Scripts/ow2ds/glyph_swap.lua` | Pure decisions for the glyph swap: preconditions, already-swapped detection, restore plan, target selection. |
| `Scripts/ow2ds/glyphs.lua` | Finds the icon data holders by walking classes, runs the swap and restore, re-checks every 30 seconds, and writes the probe's glyph section. |

The game is polled on a `LoopAsync` timer, and each poll runs through `ExecuteInGameThread`. There are no hooks: both subsystems have no instance on PC, so a hook on their handlers could never fire.

## Run the tests

```
cd lua && for t in tests/test_*.lua; do lua "$t" || exit 1; done
```

## What the tests verify

Plain `lua`, with stubs:

- Each of the seven profile types gives its protocol line, as a number or a name; clamping; every `off` outcome.
- The fallback gives a valid line for every mode on both triggers.
- Light bar lines for `Solid`, `TwoStateCycle` and `Rainbow`, from 0-1 floats or 0-255 integers.
- The state machine: equip, unequip, reload, pause, death, revive, level change, light bar enter and leave; duplicate suppression; replay after reconnect.
- The poller turns snapshot changes into events, and ignores one missed weapon lookup.
- The pipe opens lazily, retries at most once a second, calls `on_connect`, and never raises.
- The property check: a fake placeholder (a value that prints as `TrivialObject: <address>`) is absent, whether or not the class can be reflected; false and zero values are kept; inherited properties count.
- Data asset loading with a fake `LoadAsset`: the path comes from the settings default object, loading happens once, a failed load is retried only every 30 seconds, and a missing or raising `LoadAsset` does not raise.
- The probe on empty, nil and raising stubs, and on a populated fake world: enum names and values, every key and value of a data asset map, keyword-matching properties of the pawn and its weapon, OEI class counts, input-related settings, glyph asset objects, numbered files that never overwrite, and zero writes to any game object.
- `main.lua` under stubbed UE4SS (all nil, all raising, no `LoopAsync`) loads without raising, stays quiet, and writes no lines when nothing is found. A weapon with nothing readable sends nothing and logs "waiting on data" once. F8 is bound, the automatic probe fires 20 seconds after the controller class stops containing `MainMenu`, once.
- The glyph swap, against fake objects: each precondition failure writes nothing and logs which one failed (soft reference, wrong property type, property not reflected, different classes, no holder, unreadable value); a successful swap is read back, logged with before and after paths, remembered, and recognised on a second run; the intent line is flushed to the report file before the write; restore and F7; default objects are written only when nothing else holds the properties; a reverting holder is re-applied at most three times in all; `game.set` refuses any other property, nil, strings, the placeholder, invalid objects and unreflectable classes; a source check that the mod contains exactly one assignment to a game object. Under `main.lua` with a fake clock: the probe report is written and closed first, no write happens in that tick or three seconds later, the swap runs five seconds after, and F7 restores and swaps again.
- Every line emitted in these tests is checked by `tests/helper.lua`, a validator of the protocol table in `architecture.md`.

## What run 1 confirmed

From the probe at the main menu, the UE4SS log and the DLL log:

- UE4SS loaded the mod; the DLL found the DualSense; the pipe client connected.
- `FindFirstOf("PlayerController")` returns the main-menu controller (`OwMainMenuPlayerController_BP_C`), so it matches subclasses.
- Classes and members that exist:
  - `ArkansasAdaptiveTriggerSubsystem`: property `TriggerData`; functions `OnWeaponSwapped`, `OnWeaponStartReload`, `OnWeaponEndReload`, `OnWeaponAttack`, `OnUnHolsterRequested`, `OnUnequipWeapon`, `OnPossessedPawnChanged`, `OnPlayerRevive`, `OnPlayerDeath`, `OnLevelEntered`, `OnHolsterRequested`, `OnGamePauseChanged`, `OnEquipWeapon`.
  - `AdaptiveTriggerSubsystem`: function `SetTriggersEnabled`.
  - `AdaptiveTriggerDataAsset`: maps `CommonWeaponTriggerProfiles` and `CustomWeaponTriggerProfiles`.
  - `AdaptiveTriggerSettings`: property `AdaptiveTriggerData`, a soft object reference.
  - `ArkansasLightBarData`: `DefaultColour`, `DamageLightBarData` (map), `LightBarStates` (map).
  - `ArkansasLightBarSubsystem`: property `LightBarDataAsset`; functions `OnTacticalTimeDilationStart/End`, `OnPlayerTakeDamage`, `OnMedKitUsed`, `OnHazardChange`, `OnGadgetActivated/Deactivated`, `SetLightBarEnabled`, `BindPlayerDelegates`, `UnbindPlayerDelegates`.
  - Enums found: `EAdaptiveTriggerProfileType` (`/Script/D11AdaptiveTriggers`), `EAdaptiveTriggerMode` and `EPausedTriggerReason` (`/Script/ArkansasAdaptiveTriggers`), `ELightBarEffectType` and `ELightBarStateName` (`/Script/ArkansasLightBar`).
- No instance of either subsystem exists on PC, and no trigger or light bar data asset is loaded.
- UE4SS v4.0.0-40 returns a non-nil placeholder, printing as `TrivialObject: <address>`, when a property that does not exist is read. `game.is_real` and a per-class property list now guard every property read.

## What run 1 disproved

- Run 2 crashed with an access violation on the game thread, inside UE4SS's Lua engine, while the old property-poking code ran. `pcall` does not catch that, so a call being under `pcall` is not safety for object access; the checks below are made before an object is touched. The mod's first property-poking glyph strategy treated missing properties as present and attempted writes on about 140 `OEIUserSetting` and `OEIFloatSetting` objects (difficulty and HUD settings among them). That strategy is deleted. Whether any value was changed is not known from the logs; treat a settings file from run 1 with suspicion.
- There is no CommonInput: no `CommonInputSubsystem`, platform settings or controller-data classes. The CommonInput glyph strategy and `glyph_logic.lua` are deleted.
- `EGamepadIconType` is not a reflected enum.
- `WeaponTriggerProfiles`, `bIsGamePaused` on the trigger subsystem, and the guessed hooks on `OnUnEquipWeapon` (the real name is `OnUnequipWeapon`) are gone; hooks are removed altogether.

## What is still unverified

Guessed names (`names.guess`), tried in order; the placeholder fix means a wrong guess now reads as absent rather than as present:

- Player pawn: `Pawn`. Weapon on the pawn: `CurrentWeapon`, `EquippedWeapon`, `ActiveWeapon`, `Weapon`. Reload flag: `bIsReloading`, `bReloading`, `IsReloading`. Death flag: `bIsDead`, `bDead`, `IsDead`. Health: `Health`, `CurrentHealth` over `MaxHealth`. Fire mode on the weapon: `AdaptiveTriggerMode`, `TriggerMode`, `FireMode`.
- Everything about the loaded assets beyond what run 1 listed: the soft object property's Lua form (several readings are tried and logged), the map key types, how a weapon maps to an entry, the profile struct's field names as seen in the real asset (`bEnableTriggers` ... from the executable's strings), and whether the asset path read from `AdaptiveTriggerSettings` loads with `LoadAsset`.
- Where the light bar asset path lives. The mod looks at `ArkansasLightBarSubsystem`'s default object property `LightBarDataAsset` and logs what it finds; the probe lists loaded objects by name.
- Enum numbering, each kept in one table: `profile.TYPE_ORDER`, `fallback.MODE_ORDER`, `lightbar.EFFECT_ORDER`. The probe prints the real values.
- How the game decides pause, death, reload and the active light bar state without the subsystems. No source for any of these is wired yet, so only the guessed flags above feed the state machine.
- The glyph mechanism, all inferred from names in the executable and not observed: a class `IndianaUIControllerIconsData`; some class with the adjacent properties `XboxControllerData` and `SonyControllerData` (neighbours `GlobalUIColorsData`, `IndianaUIAudioData`, `CraftingBonusIcons`, `WeaponModSlotIcons`); a widget-side class with `XboxButtonReplacement`, `Ps5ButtonReplacement`, `GamepadKeybindDisplay`, `CurrentGamepadTexture`. That the two data properties are `ObjectProperty` members holding objects of one class, that pointing the Xbox one at the Sony object changes the prompts, and when widgets pick it up, are all untested. The settings are `OEIUserSetting` objects under `/Game/UI/Menus/SettingsMenu/...`; the probe dumps those with a Gamepad, Controller, Icon, Glyph, Hotkey or Input name, and any object named `SonyControllerIcons`, `XboxOneControllerIcons`, `GamepadGlyphSet`, `GamepadSelector` or `ControllerMappings`.
- Whether `os.clock` is wall time (it is the pipe's retry clock), opening the pipe with `io.open(path, "w")` (worked in run 1: the DLL logged the connection), the DLL tolerating the 2 second `hello 1` keepalive.
- A weapon that exposes a fire mode under one of the guessed names gets the built-in fallback effect for that mode, which is this mod's own taste call, not game data; with no readable mode nothing is sent. Loading a data asset is tried every 30 seconds, ten times at most, then logged once as given up.
- Fallback effect numbers are a taste call. `low_health` and `default_lightbar` are this mod's own features, off unless configured.

## The glyph swap

On by default (`glyphs = true`). It looks for the game's own PlayStation icon data and points the Xbox slot at it, so the game draws PlayStation prompts.

1. **Find.** It walks every live class (not a guessed name) for one that declares a property named `XboxControllerData`, `SonyControllerData` or `Ps5ButtonReplacement`, skipping engine module classes only to keep the walk short. It then collects the live instances of those classes and their class default objects. The probe makes the same walk and reports it.
2. **Decide.** A holder is swapped only when all of these hold, and otherwise nothing is written and the log (and the report) says exactly which one failed: the holder is valid; both `XboxControllerData` and `SonyControllerData` are reflected members of its class; both are `ObjectProperty` (a soft reference stops the run, and the log shows what the value looks like, because a soft pointer is not written by guesswork); both current values are real, valid objects with a readable path; both are of the same class; they are not already the same object. A default object (`Default__` in its name) is written only when no other holder exists. At most eight holders are written in one run.
3. **Write.** `XboxControllerData` is set to the object `SonyControllerData` holds, then read back; a mismatch is logged and not recorded as a swap. The original object is kept in Lua, so a second run can say "swapped by this mod already", and so F7 can undo it.
4. **Order.** The automatic probe report is written and its file closed first. Five seconds after that file is closed the swap runs (and if the report could not be written, the swap is not attempted) and writes `ow2ds_glyphs_<n>.txt` beside the probe report. That file is flushed after every line, and the line "about to write ..." with both paths is written and flushed, and logged, immediately before the write, so a crash leaves the intent on disk. UE4SS offers no documented way to flush its own log, so the mod flushes standard output only, which may do nothing there.
5. **After.** Widgets already built keep the icons they resolved, so prompts may update only for newly created widgets; the mod does not try to refresh the UI. Every 30 seconds the swap is re-checked read-only; a new holder object gets the same preconditions, and a holder the game reverted is re-applied, three writes in all.
6. **Undo.** F7 restores the original where the property still holds what this mod wrote, and only if the holder and the original icon data are found again by path and are valid (the original may have been freed once nothing pointed at it; handles are not trusted across ticks); pressing F7 again swaps again. The key is only bound when `Key.F7` exists.

**The mod's only game writes** are these two, the swap and its restore, and both are `game.set` on the property `XboxControllerData`. `game.set` refuses any other property name, an invalid object, a class whose properties cannot be reflected, a property that is not in the class's reflected list or is not an `ObjectProperty`, a value that is not a valid object, and a default object unless it is the only holder. There is no other assignment to a game object anywhere in the mod; a test checks the source for that.

## UE4SS APIs, against docs.ue4ss.com

Confirmed from the docs:

- `RegisterHook(name, cb1, cb2)`, `LoopAsync(ms, cb)` (return `true` to stop; marked deprecated; thread undocumented).
- `LoadAsset(path)`: one string argument, "Path and name of the asset", and it "must only be called from within the game thread". The return value is not documented, so the mod does not use it and looks the asset up with `FindAllOf` afterwards.
- `RegisterKeyBind(key, callback)` and `RegisterKeyBind(key, modifiers, callback)`, with `Key.O` and `ModifierKey.CONTROL` as the examples. The callback's thread is not documented, so it hops to the game thread. `Key.F8` is not listed on the page; the mod checks it exists before binding.
- `UEnum:ForEachName(function(name, value))`, `GetNameByValue`, `GetEnumNameByIndex`.
- `UStruct:GetSuperStruct()`, `ForEachProperty(function(property))`, `ForEachFunction(function(function))`; returning `true` stops the loop.
- `ForEachUObject(function(object, chunk, index))`. Whether returning a value stops it is not documented, so the probe also ignores objects after its time cap.
- `UObject:GetFullName/GetFName/GetClass/GetOuter/IsA`, property access by name, `GetPropertyValue`. `IsValid` is not on the UObject page but is used throughout the docs' examples and by run 1.
- `TArray:ForEach(function(index, elem))` with `elem:get()`; `TMap:ForEach(function(key, value))`, `#map` for the size, `Find` (throws on a missing key), `Contains`.
- `Property:GetFullName/GetFName/GetClass/IsA`.

Not confirmed from the docs: `FindFirstOf`, `FindAllOf` and `StaticFindObject` signatures (all worked in run 1), `ExecuteInGameThread`, `ExecuteWithDelay`, subclass methods such as `StructProperty:GetStruct` (tried under `pcall` by the probe, with the route that worked written into the report), and whether a soft object value in Lua supports any of the readings tried.

## The probe

Set `probe = true` in `Scripts/config.lua` (or run the installer with `-Probe`). Reports are numbered beside the first one and never overwrite: `ow2ds_probe.txt`, `ow2ds_probe_2.txt`, `ow2ds_probe_3.txt`, in the mod folder or beside `probe_path`. Each run logs the path it wrote.

- **On demand:** press F8 in game.
- **Automatically:** once, 20 seconds after the player controller's class stops being the main-menu one.

A run is read-only. It stops at a time cap of 40 seconds (12 of those for the scan over every live object) and a size cap of 3 MB, and says so at the end of the report if it did. The scan can hitch the game for a few seconds.

A report also lists, in its glyph section, every class found to declare `XboxControllerData`, `SonyControllerData` or `Ps5ButtonReplacement`, their instances and default objects with class chain and the two property values as object paths, a full property dump of the two referenced icon data objects, a full dump of the `Ps5ButtonReplacement` holders, and every live `IndianaUIControllerIconsData`. The class walk is capped by time (12 seconds) and the report says if it stopped early.

A report holds, in order: the members of the trigger and light bar classes; every listed enum with its names and numbers; the two data assets in full (every key of every map, every profile field) when they could be loaded, or "not loaded"; the player controller and pawn class chains with every property whose name contains weapon, equip, holster, reload, ammo, health, death, dead, gadget, inventory or hazard, following object references one level; the same for the first weapon-class object owned by the pawn; the object scan summary; the distinct `OEI` classes with counts; the full properties of OEI settings with a Gamepad, Controller, Icon, Glyph, Hotkey or Input name; and every loaded object named like one of the glyph assets.

What to send back: every `ow2ds_probe*.txt`, the UE4SS log, and the DLL log. For the best report, take one at the main menu, one in a level with a weapon holstered, one with a weapon equipped, and one while reloading, by pressing F8 each time. Say which weapon was in hand.
