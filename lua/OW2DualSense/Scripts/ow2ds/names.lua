-- Every game-side name the mod relies on, in one place so docs/lua-mod.md can list them.
-- `recon` names appear in the game's executable strings (docs/game-recon.md); none has
-- been seen at runtime. `guess` names are this mod's own guesses and are tried in order.
local M = {}

M.recon = {
  trigger_subsystem = "ArkansasAdaptiveTriggerSubsystem",
  trigger_data_asset = "AdaptiveTriggerDataAsset",
  lightbar_subsystem = "ArkansasLightBarSubsystem",
  lightbar_data = "ArkansasLightBarData",
  weapon_profiles_prop = "WeaponTriggerProfiles",
  fire_prop = "MainFireProfile",
  alt_prop = "AlternativeFireProfile",
  paused_prop = "bIsGamePaused",
  lightbar_states_prop = "LightBarStates",
  profile_fields = {
    "bEnableTriggers", "AdaptiveTriggerProfile", "FeedbackPosition", "FeedbackStrength",
    "SlopeStartPos", "SlopeEndPos", "SlopeStartStrength", "SlopeEndStrength",
    "WeaponStartPos", "WeaponEndPos", "WeaponStrength",
    "VibrationPosition", "VibrationAmplitude", "VibrationFrequency",
  },
  profile_arrays = { "MultiPosFBStrengths", "MultiPosVibeAmplitudes" },
  profile_scalars_extra = { "MultiPosVibeFrequency" },
  lightbar_fields = { "PresentationEffect", "BaseColour", "SecondaryColour", "ColorCycleDuration" },
  hooks = {
    { "/Script/ArkansasAdaptiveTriggers.ArkansasAdaptiveTriggerSubsystem:OnEquipWeapon" },
    { "/Script/ArkansasAdaptiveTriggers.ArkansasAdaptiveTriggerSubsystem:OnUnEquipWeapon" },
    { "/Script/ArkansasAdaptiveTriggers.ArkansasAdaptiveTriggerSubsystem:OnWeaponStartReload" },
    { "/Script/ArkansasAdaptiveTriggers.ArkansasAdaptiveTriggerSubsystem:OnWeaponEndReload" },
    { "/Script/ArkansasAdaptiveTriggers.ArkansasAdaptiveTriggerSubsystem:OnGamePauseChanged" },
    { "/Script/ArkansasAdaptiveTriggers.ArkansasAdaptiveTriggerSubsystem:OnLevelEntered" },
    { "/Script/ArkansasAdaptiveTriggers.ArkansasAdaptiveTriggerSubsystem:OnPlayerDeath" },
    { "/Script/ArkansasAdaptiveTriggers.ArkansasAdaptiveTriggerSubsystem:OnPlayerRevive" },
  },
  glyph = {
    icon_type_enum = "EGamepadIconType", can_change_prop = "bCanChangeGamepadType",
    setting_tag = "OEIUserSetting.UserInterface.Input.HotkeyIcons",
    glyph_set = "GamepadGlyphSet", sony_icons = "SonyControllerIcons",
  },
}

M.guess = {
  controller_class = "PlayerController",   -- an Engine class; whether FindFirstOf matches subclasses is unconfirmed
  pawn_prop = "Pawn",
  weapon_props = { "CurrentWeapon", "EquippedWeapon", "ActiveWeapon", "Weapon" },
  reload_props = { "bIsReloading", "bReloading", "IsReloading" },
  dead_props = { "bIsDead", "bDead", "IsDead" },
  health_props = { "Health", "CurrentHealth" },
  max_health_props = { "MaxHealth" },
  mode_props = { "AdaptiveTriggerMode", "TriggerMode", "FireMode" },
  lightbar_active_props = { "CurrentState", "ActiveState", "CurrentLightBarState", "ActiveLightBarState" },
  glyph_type_props = { "GamepadIconType", "GamepadType", "IconType", "CurrentGamepadType" },
  glyph_classes = { "GamepadSelector_BP_C", "GamepadGlyphSet", "OEIUserSettings", "OEIUserSetting" },
  commonui_class = "CommonInputSubsystem",  -- engine class; only relevant if the game uses CommonUI
}

-- Classes the probe reports on (instance present or not, then properties and functions).
M.probe_classes = {
  "ArkansasAdaptiveTriggerSubsystem", "AdaptiveTriggerSubsystem", "AdaptiveTriggerDataAsset", "AdaptiveTriggerSettings",
  "D11LightBarSubsystem", "ArkansasLightBarSubsystem", "ArkansasLightBarData",
  "PlayerController", "GamepadGlyphSet", "CommonInputSubsystem", "OEIUserSettings",
}
M.probe_enums = { "EAdaptiveTriggerProfileType", "EAdaptiveTriggerMode", "ELightBarEffectType", "ELightBarStateName", "EGamepadIconType", "EPausedTriggerReason" }

return M
