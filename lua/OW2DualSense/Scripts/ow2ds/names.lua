-- Every game-side name the mod relies on, in one place so docs/lua-mod.md can list them.
-- `recon` names were seen in the first real run (docs/lua-mod.md says which and how).
-- `guess` names are this mod's own guesses, tried in order, still unconfirmed.
-- Names the run disproved are deleted, not kept.
local M = {}

M.recon = {
  -- Confirmed to exist as classes by run 1 (probe at the main menu).
  trigger_subsystem = "ArkansasAdaptiveTriggerSubsystem",   -- property TriggerData; no instance on PC
  trigger_data_asset = "AdaptiveTriggerDataAsset",           -- maps CommonWeaponTriggerProfiles, CustomWeaponTriggerProfiles
  trigger_maps = { "CommonWeaponTriggerProfiles", "CustomWeaponTriggerProfiles" },
  trigger_settings_cdo = "/Script/ArkansasAdaptiveTriggers.Default__AdaptiveTriggerSettings",
  trigger_settings_prop = "AdaptiveTriggerData",             -- a soft object reference
  lightbar_subsystem = "ArkansasLightBarSubsystem",          -- property LightBarDataAsset; no instance on PC
  lightbar_subsystem_cdo = "/Script/ArkansasLightBar.Default__ArkansasLightBarSubsystem",
  lightbar_asset_prop = "LightBarDataAsset",
  lightbar_data = "ArkansasLightBarData",                    -- DefaultColour, DamageLightBarData, LightBarStates
  lightbar_maps = { "DamageLightBarData", "LightBarStates" },
  -- Field names from the game's executable strings; their presence in the loaded asset is not yet seen.
  profile_fields = {
    "bEnableTriggers", "AdaptiveTriggerProfile", "FeedbackPosition", "FeedbackStrength",
    "SlopeStartPos", "SlopeEndPos", "SlopeStartStrength", "SlopeEndStrength",
    "WeaponStartPos", "WeaponEndPos", "WeaponStrength",
    "VibrationPosition", "VibrationAmplitude", "VibrationFrequency",
  },
  profile_arrays = { "MultiPosFBStrengths", "MultiPosVibeAmplitudes" },
  profile_scalars_extra = { "MultiPosVibeFrequency" },
  profile_struct_fields = { "MainFireProfile", "AlternativeFireProfile" },
  lightbar_fields = { "PresentationEffect", "BaseColour", "SecondaryColour", "ColorCycleDuration" },
}

-- Enums found by run 1, by full path.
M.enums = {
  "/Script/D11AdaptiveTriggers.EAdaptiveTriggerProfileType",
  "/Script/ArkansasAdaptiveTriggers.EAdaptiveTriggerMode",
  "/Script/ArkansasAdaptiveTriggers.EPausedTriggerReason",
  "/Script/ArkansasLightBar.ELightBarEffectType",
  "/Script/ArkansasLightBar.ELightBarStateName",
}

M.guess = {
  controller_class = "PlayerController",   -- found the main-menu controller in run 1, so FindFirstOf does match subclasses
  pawn_prop = "Pawn",
  weapon_props = { "CurrentWeapon", "EquippedWeapon", "ActiveWeapon", "Weapon" },
  reload_props = { "bIsReloading", "bReloading", "IsReloading" },
  dead_props = { "bIsDead", "bDead", "IsDead" },
  health_props = { "Health", "CurrentHealth" },
  max_health_props = { "MaxHealth" },
  mode_props = { "AdaptiveTriggerMode", "TriggerMode", "FireMode" },
}

-- Classes whose members the probe lists (instance or not).
M.probe_classes = {
  "ArkansasAdaptiveTriggerSubsystem", "AdaptiveTriggerSubsystem", "AdaptiveTriggerDataAsset", "AdaptiveTriggerSettings",
  "D11LightBarSubsystem", "ArkansasLightBarSubsystem", "ArkansasLightBarData",
}
-- Script packages to look a class up in when no instance exists.
M.probe_packages = { "ArkansasAdaptiveTriggers", "D11AdaptiveTriggers", "ArkansasLightBar", "D11DualSenseLightBar" }

return M
