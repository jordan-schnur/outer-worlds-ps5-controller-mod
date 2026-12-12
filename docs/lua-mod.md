# The Lua mod

`lua/OW2DualSense/` is a UE4SS Lua mod (RE-UE4SS, Lua 5.4; run 1 used build v4.0.0-40). It reads the game's PS5 data, follows the player's weapon and status, and writes protocol lines (see "The pipe protocol" in `architecture.md`) to `\\.\pipe\ow2ds`.

Where it stands after run 1: the DLL found the DualSense and the mod's pipe client connected, but the game's trigger and light bar subsystems do not exist on PC and their data assets are not loaded. The mod now loads the data itself and dumps it. It sends no trigger effect until a weapon's real data can be read, and it writes nothing to the game for button glyphs.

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
| `Scripts/ow2ds/dump.lua`, `probe.lua`, `glyphs.lua` | The read-only probe. `glyphs.lua` is the glyph section of the probe, nothing more. |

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

- The mod's first property-poking glyph strategy treated missing properties as present and attempted writes on about 140 `OEIUserSetting` and `OEIFloatSetting` objects (difficulty and HUD settings among them). That strategy is deleted. Whether any value was changed is not known from the logs; treat a settings file from run 1 with suspicion.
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
- The glyph mechanism. The settings are `OEIUserSetting` objects under `/Game/UI/Menus/SettingsMenu/...`; the probe dumps those with a Gamepad, Controller, Icon, Glyph, Hotkey or Input name, and any object named `SonyControllerIcons`, `XboxOneControllerIcons`, `GamepadGlyphSet`, `GamepadSelector` or `ControllerMappings`.
- Whether `os.clock` is wall time (it is the pipe's retry clock), opening the pipe with `io.open(path, "w")` (worked in run 1: the DLL logged the connection), the DLL tolerating the 2 second `hello 1` keepalive.
- A weapon that exposes a fire mode under one of the guessed names gets the built-in fallback effect for that mode, which is this mod's own taste call, not game data; with no readable mode nothing is sent. Loading a data asset is tried every 30 seconds, ten times at most, then logged once as given up.
- Fallback effect numbers are a taste call. `low_health` and `default_lightbar` are this mod's own features, off unless configured.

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

A run is read-only. It stops at a time cap of 25 seconds (8 of those for the scan over every live object) and a size cap of 3 MB, and says so at the end of the report if it did. The scan can hitch the game for a few seconds.

A report holds, in order: the members of the trigger and light bar classes; every listed enum with its names and numbers; the two data assets in full (every key of every map, every profile field) when they could be loaded, or "not loaded"; the player controller and pawn class chains with every property whose name contains weapon, equip, holster, reload, ammo, health, death, dead, gadget, inventory or hazard, following object references one level; the same for the first weapon-class object owned by the pawn; the object scan summary; the distinct `OEI` classes with counts; the full properties of OEI settings with a Gamepad, Controller, Icon, Glyph, Hotkey or Input name; and every loaded object named like one of the glyph assets.

What to send back: every `ow2ds_probe*.txt`, the UE4SS log, and the DLL log. For the best report, take one at the main menu, one in a level with a weapon holstered, one with a weapon equipped, and one while reloading, by pressing F8 each time. Say which weapon was in hand.
