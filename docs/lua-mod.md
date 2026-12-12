# The Lua mod

`lua/OW2DualSense/` is a UE4SS Lua mod (RE-UE4SS, Lua 5.4). It reads the game's PS5 data, follows the player's weapon and status, and writes protocol lines (see "The pipe protocol" in `architecture.md`) to `\\.\pipe\ow2ds`. No one has run it in the game yet.

## Layout

| File | Role |
|---|---|
| `Scripts/main.lua` | Entry point. Wiring only; the whole of it runs under `pcall`. |
| `Scripts/config.lua` | The user's settings. Invalid values fall back to defaults. |
| `Scripts/ow2ds/profile.lua` | Game trigger profile table to a `trigger` line, with clamping. Pure. |
| `Scripts/ow2ds/fallback.lua` | Built-in effect per `EAdaptiveTriggerMode` when the game's profile cannot be read. Pure. |
| `Scripts/ow2ds/lightbar.lua` | Light bar state to a `lightbar` line. Pure. |
| `Scripts/ow2ds/state.lua` | Event-driven state machine; returns the lines to send, never a repeat. Pure. |
| `Scripts/ow2ds/poller.lua` | Snapshot-to-event diffing. Pure. |
| `Scripts/ow2ds/settings.lua`, `log.lua` | Config validation, logging. Pure. |
| `Scripts/ow2ds/glyph_logic.lua` | Decision logic for the glyph switch: discovery of the Sony name, candidate order, read-back, restore, re-apply rate limit. Pure. |
| `Scripts/ow2ds/pipe.lua` | Lazy pipe client, retry at most once a second, never raises. `io` and the clock are injected. |
| `Scripts/ow2ds/names.lua` | Every game-side name the mod uses, split into `recon` (from `game-recon.md`) and `guess`. |
| `Scripts/ow2ds/game.lua`, `glyphs.lua`, `probe.lua` | The only modules that touch UE4SS objects. Not unit-tested. |

The game is polled on a `LoopAsync` timer, and each poll runs through `ExecuteInGameThread`. Hooks on the game's trigger subsystem handlers are optional accelerators that only trigger an early poll.

## Run the tests

```
cd lua && for t in tests/test_*.lua; do lua "$t" || exit 1; done
```

## What the tests verify

Plain `lua`, with stubs:

- Each of the seven profile types gives the protocol line for it, as a number or a name; clamping; the `off` outcomes (profile `None`, triggers disabled, missing fields, weapon or slope end not after start, empty zone arrays, NaN).
- The fallback gives a valid line for every mode on both triggers.
- Light bar lines for `Solid`, `TwoStateCycle` and `Rainbow`, from 0-1 floats or 0-255 integers, with explicit and automatic encoding; degenerate input becomes a solid colour or `lightbar reset`.
- The state machine: equip, unequip, reload start and end, pause, death, revive, level change, light bar enter and leave, and that triggers are held while any pause reason is active; duplicate suppression per target; replay after reconnect; the optional default colour and low health tint.
- The poller turns snapshot changes into the right events.
- The pipe opens lazily, retries at most once a second after a failed open or write, calls `on_connect` on each connection, and never raises, including when `open`, the handle, the clock or `on_connect` raise.
- `main.lua` loads under stubbed UE4SS globals (all nil, all raising, no `LoopAsync`) without raising, stays quiet and writes no lines when nothing is found (the 2 second keepalive `hello 1` does open the pipe, which the DLL tolerates because `hello` is optional); and with a fake world it carries a profile to the pipe, replays, suppresses duplicates and releases on pause. The fake world answers to this mod's own guessed names, so that test proves wiring, not the game.
- - The glyph decision logic: the Sony name is discovered from loaded controller data and tried first, then the candidate list in order; a candidate counts only if `GetCurrentGamepadName` reads it back; a refusal restores the original name; re-applying happens only when the Sony name is lost, at most every 5 seconds (60 after a refusal, unless the instance changed). A fake CommonInput subsystem exercises `glyphs.lua` end to end.
- `probe` and `glyphs` do not raise and report misses when no class exists.
- Every line emitted in these tests is checked by `tests/helper.lua`, a validator of the protocol table in `architecture.md`.

## What is unverified until run in the game

Nothing below has been observed. Names under "From the recon" come from the executable's strings; names under "Guessed" were invented by this mod.

From the recon, unconfirmed at runtime:

- Classes: `ArkansasAdaptiveTriggerSubsystem`, `AdaptiveTriggerDataAsset`, `ArkansasLightBarSubsystem`, `ArkansasLightBarData`, and whether `FindFirstOf` and `FindAllOf` find them by those short names.
- That `WeaponTriggerProfiles` is reachable on a weapon, or as a map in an `AdaptiveTriggerDataAsset`, and holds `MainFireProfile` (read as the right trigger) and `AlternativeFireProfile` (read as the left).
- The trigger profile field names, as listed in `game-recon.md`, and that the arrays arrive as `TArray`.
- `bIsGamePaused` on the trigger subsystem, read as the pause state.
- `LightBarStates` as a map on `ArkansasLightBarData`, and the fields `PresentationEffect`, `BaseColour`, `SecondaryColour`, `ColorCycleDuration`, with colour channels named `R`, `G`, `B`.
- Hook paths `/Script/ArkansasAdaptiveTriggers.ArkansasAdaptiveTriggerSubsystem:<handler>` for `OnEquipWeapon`, `OnUnEquipWeapon`, `OnWeaponStartReload`, `OnWeaponEndReload`, `OnGamePauseChanged`, `OnLevelEntered`, `OnPlayerDeath`, `OnPlayerRevive`. They may be delegate handlers rather than UFunctions; a failed hook is logged and polling carries on.
- The glyph names: `EGamepadIconType`, `bCanChangeGamepadType`, `GamepadGlyphSet`, `SonyControllerIcons`, `XboxOneControllerIcons`. The setting tag `OEIUserSetting.UserInterface.Input.HotkeyIcons` is not used: no write strategy is known for it.
- Enum numbering, each kept in one table: `EAdaptiveTriggerProfileType` (`profile.TYPE_ORDER`), `EAdaptiveTriggerMode` (`fallback.MODE_ORDER`), `ELightBarEffectType` (`lightbar.EFFECT_ORDER`), and `EGamepadIconType::PS5` as `1` (`glyphs.PS5_VALUE`). Enum names are accepted too, so a game that hands back names is unaffected.

Guessed (`names.guess`), tried in order and logged once on failure:

- Finding the player: `FindFirstOf("PlayerController")` matching the game's subclass, then the `Pawn` property.
- Weapon on the pawn: `CurrentWeapon`, `EquippedWeapon`, `ActiveWeapon`, `Weapon`.
- Reload flag on the weapon: `bIsReloading`, `bReloading`, `IsReloading`.
- Death flag on the pawn: `bIsDead`, `bDead`, `IsDead`.
- Health on the pawn: `Health`, `CurrentHealth`, with `MaxHealth`.
- Fire mode on the weapon: `AdaptiveTriggerMode`, `TriggerMode`, `FireMode`.
- Active light bar state on `ArkansasLightBarSubsystem`: `CurrentState`, `ActiveState`, `CurrentLightBarState`, `ActiveLightBarState`.
- The CommonInput route, the first glyph strategy. It is inferred from the recon's names and the engine source as remembered, not observed: that the game uses Unreal's CommonInput plugin at all; `CommonInputSubsystem` with `GetCurrentGamepadName()` and `SetGamepadInputType(FName)`; `CommonInputPlatformSettings` (or a Windows subclass, `WindowsCommonInputPlatformSettings`) with `bCanChangeGamepadType`, `DefaultGamepadName` and `ControllerData`; controller data objects with `GamepadName`, found as `CommonInputBaseControllerData`, `SonyControllerIcons_C` or `XboxOneControllerIcons_C`; that `FindAllOf` returns those objects and the subsystem instance rather than only default objects; and that a string argument converts to an `FName` in UE4SS. The fallback Sony names `PS5`, `PlayStation`, `DualSense`, `Sony`, `PS4` are guesses. I tried to confirm the engine signatures at dev.epicgames.com, but the pages render client-side and returned nothing, so none is confirmed from docs.
- The later fallback strategy, which pokes a property on objects of the classes `GamepadSelector_BP_C`, `GamepadGlyphSet`, `OEIUserSettings`, `OEIUserSetting`, with names `GamepadIconType`, `GamepadType`, `IconType`, `CurrentGamepadType`.
- The probe's class list and `/Script/<package>` search order.

Other unverified behaviour:

- Whether `LoopAsync`'s callback may call `ExecuteInGameThread` (the docs do not say which thread `LoopAsync` runs on). `os.clock` as the pipe clock (wall time in the MSVC runtime, which is how Windows builds of Lua behave, but not checked).
- Whether the game's colours are linear; `lightbar.to_line` takes an `srgb` option that is off.
- Opening the pipe with `io.open(path, "w")` on a Windows named pipe, and the DLL tolerating the 2 second `hello 1` keepalive.
- Glyph switching in its entirety. It is on by default (`glyphs = true`) because the first strategy reads the name back and restores the original when refused; set it to `false` to rule it out. The first attempt runs 10 seconds after start-up; a refusal is logged with the settings object's `bCanChangeGamepadType`, `DefaultGamepadName` and `ControllerData`.
- Fallback effect numbers are a taste call, not the game's.
- `low_health` and `default_lightbar` are this mod's own features, off unless configured.

UE4SS signatures checked against docs.ue4ss.com: `RegisterHook(name, cb1, cb2)` (for `/Script/` paths `cb1` runs before and `cb2` after; callbacks receive the context object, then the parameters), `LoopAsync(ms, cb)` (returning `true` stops it; the page also marks it deprecated), `UObject:GetFullName/GetFName/GetClass` and property access by name, `TArray:ForEach(function(index, elem))` with `elem:get()`. Not confirmed: `IsValid`, `ForEachProperty`, `ForEachFunction`, `FindFirstOf`, `FindAllOf`, `StaticFindObject`, `ExecuteInGameThread`, `ExecuteWithDelay`, `RegisterKeyBind` and `TMap:ForEach`; each is called through `pcall` and treated as possibly absent.

## Running the probe, and what to send back

1. Install UE4SS for the game and copy `lua/OW2DualSense/` into its `Mods/` folder. `enabled.txt` turns the mod on.
2. Edit `Scripts/config.lua`: set `probe = true`. Optionally set `log_level = "debug"`.
3. Start the game, load a save, and equip a weapon. The report is written 30 seconds after start-up, and again whenever you press F10 (the F10 binding is itself unverified). Run it with a weapon in hand and again at the main menu.
4. The report is `ow2ds_probe.txt` in the mod folder, or at `probe_path` if set.
5. Send back: `ow2ds_probe.txt`, the UE4SS log (`UE4SS.log`), and the DLL's log. Say which weapon was equipped and whether the triggers moved.

The report lists, for each class of interest, whether an instance exists, its properties and functions with their types, the current property values, whether the three enums exist, every CommonInput object (the subsystem with `GetCurrentGamepadName()`, platform settings, and each controller-data object with its `GamepadName`), and the contents of every `AdaptiveTriggerDataAsset` and `ArkansasLightBarData`. A name that does not exist shows as `none` or `not found`. The next pass replaces `names.guess` with the real names.
