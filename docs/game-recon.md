# Game recon

What the Steam build of The Outer Worlds 2 already contains, read from the executable's strings and the IoStore tables of contents on 2026-12-11. Names only; nothing here was observed at runtime, so treat class and property relationships as unverified until the probe script confirms them in a running game.

## Install layout (Steam)

- Root: `steamapps/common/TheOuterWorlds2/`
- Project name: `Arkansas`
- Executable: `Arkansas/Binaries/Win64/TheOuterWorlds2-Win64-Shipping.exe`
- Paks: `Arkansas/Content/Paks/` (IoStore: `.utoc`, `.ucas`, `.pak`)
- Settings: `%LOCALAPPDATA%/Arkansas/Saved/Config/Windows/GameUserSettings.ini`
- Engine: Unreal Engine 5.4, per the UE4SS custom game config for this game. Unconfirmed from the binary.

## Input

- The executable imports `XINPUT1_4.dll`, so a proxy DLL of that name beside the executable is loaded in place of the system one.
- It also imports `SETUPAPI.dll` and the raw input functions. No `GameInput.dll` ships with the game.

## Dormant PS5 features in the PC build

Script packages: `/Script/D11AdaptiveTriggers`, `/Script/ArkansasAdaptiveTriggers`, `/Script/D11DualSenseLightBar`, `/Script/ArkansasLightBar`.

Classes: `UAdaptiveTriggerSubsystem`, `UArkansasAdaptiveTriggerSubsystem`, `UAdaptiveTriggerDataAsset`, `UAdaptiveTriggerSettings`, `UD11LightBarSubsystem`, `UArkansasLightBarSubsystem`, `UArkansasLightBarData`.

`UArkansasAdaptiveTriggerSubsystem` handlers: `OnEquipWeapon`, `OnUnEquipWeapon`, `OnWeaponAttack`, `OnWeaponStartReload`, `OnWeaponEndReload`, `OnGamePauseChanged`, `OnLevelEntered`, `OnPlayerDeath`, `OnPlayerRevive`.

Trigger profile fields (one struct, selected by `AdaptiveTriggerProfile`):

| Field | Used by profile type |
|---|---|
| `bEnableTriggers` | all |
| `AdaptiveTriggerProfile` (`EAdaptiveTriggerProfileType`) | selector |
| `FeedbackPosition`, `FeedbackStrength` | `Feedback` |
| `SlopeStartPos`, `SlopeEndPos`, `SlopeStartStrength`, `SlopeEndStrength` | `SlopeFeedback` |
| `WeaponStartPos`, `WeaponEndPos`, `WeaponStrength` | `Weapon` |
| `VibrationPosition`, `VibrationAmplitude`, `VibrationFrequency` | `Vibration` |
| `MultiPosFBStrengths` | `MultiPositionFeedback` |
| `MultiPosVibeAmplitudes`, `MultiPosVibeFrequency` | `MultiPositionVibration` |

`EAdaptiveTriggerProfileType`: `None`, `Feedback`, `Weapon`, `Vibration`, `SlopeFeedback`, `MultiPositionFeedback`, `MultiPositionVibration`. These are the names of Sony's trigger effect API.

`EAdaptiveTriggerMode`: `Disabled`, `Automatic`, `SemiAutomatic`, `Burst`, `Charge`, `BurstCharge`, `Melee`, `Custom`.

Nearby names: `WeaponTriggerProfiles`, `MainFireProfile`, `AlternativeFireProfile`, `EPausedTriggerReason` (`GamePaused`, `Holster`, `Reload`, `Death`, `LevelTransition`, `Initialisation`), `ClampedMultiPositionValue`, `bIsGamePaused`.

Console variable: `D11.AdaptiveTriggers.StrengthScalar`.

Light bar: `LightBarStates` (keyed map), `LightBarStateData` with `BaseColour`, `SecondaryColour`, `ColorCycleDuration`, `PresentationEffect` (`ELightBarEffectType`: `Solid`, `TwoStateCycle`, `Rainbow`). `ELightBarStateName`: `MedKit`, `NRayScanner`, `ShieldProjector`, `TacticleTimeDilation`, `ZyraniumPoisoning`, `ZyraniumProximity`. Also `DamageLightBarData`.

Settings: `SetControllerAdaptiveTriggersEnabled`, `GetControllerAdaptiveTriggersEnabled`, `SetControllerLightBarEnabled`, `GetControllerLightBarEnabled`. In `GameUserSettings.ini`: `bControllerAdaptiveTriggersEnabled`, `bControllerLightBarEnabled`, `bControllerRumbleEnabled`.

## Glyphs

- `EGamepadIconType` has `XBOX` and `PS5`.
- Properties: `bCanChangeGamepadType`, `Ps5ButtonReplacement`, `XboxButtonReplacement`, `SonyControllerData`, `XboxControllerData`, `GamePadLayoutOptions`.
- Setting tag: `OEIUserSetting.UserInterface.Input.HotkeyIcons`.
- Assets: `SonyControllerIcons.uasset`, `XboxOneControllerIcons.uasset`, `GamepadGlyphSet.uasset`, `GamepadSelector_BP.uasset`, `T_UI_Settings_ControllerMappings_PS5.uasset`.

## Assets for the PS5 features

`AdaptiveTriggerProfiles.uasset`, `ArkansasLightBar_DA.uasset`, and folders named `ArkansasDualSenseFeatures`, `AdaptiveTriggers` and `Dualsense`.

## Platform switches seen

`EPlatformFamily` (`PC`, `PS5`, `Xbox`, `Switch`), `bIsFakePlatform`, `bForceGamepadOnly`.
