-- Every game-side name the mod touches, each with the SDK header (UE4SS C++ header dump of the
-- running game) and class it came from, and "dump" where the live object dump of a gameplay
-- session (run 5) also showed it. Nothing is here that neither source defines.
local M = {}

-- Classes looked up by short name with FindFirstOf / FindAllOf.
M.classes = {
  controller = "IndianaPlayerController",      -- Arkansas.hpp AIndianaPlayerController; dump: IndianaPlayerController_BP_C in gameplay
  trigger_asset = "AdaptiveTriggerDataAsset",  -- ArkansasAdaptiveTriggers.hpp UAdaptiveTriggerDataAsset
  lightbar_asset = "ArkansasLightBarData",     -- ArkansasLightBar.hpp UArkansasLightBarData
}

-- Objects looked up by path with StaticFindObject.
M.paths = {
  trigger_settings = "/Script/ArkansasAdaptiveTriggers.Default__AdaptiveTriggerSettings",  -- dump
  lightbar_settings = "/Script/ArkansasLightBar.Default__LightBarSettings",                -- dump
  -- The PC build leaves both settings pointers empty (run 6 read nil), so these are the fallback.
  -- Found in the game's pak directory index, not in the headers or the dump.
  trigger_asset = "/Game/Blueprints/Player/ForceFeedback/AdaptiveTriggers/AdaptiveTriggerProfiles.AdaptiveTriggerProfiles",
  -- Content of the ArkansasDualSenseFeatures plugin; the plugin's mount point is assumed to be its name.
  lightbar_asset = "/ArkansasDualSenseFeatures/ArkansasLightBar_DA.ArkansasLightBar_DA",
  global_ui_data = "/Game/UI/GlobalUIData.GlobalUIData",                                   -- dump: class /Script/Arkansas.GlobalUIData
}

-- Properties read. Format: name = "Header.hpp ClassName" (the class that declares it).
M.props = {
  Pawn = "Engine.hpp AController (dump: /Script/Engine.Controller:Pawn)",
  EquipmentComponent = "Arkansas.hpp AIndianaCharacter",
  HealthComponent = "Arkansas.hpp AIndianaCharacter",
  TacticalTimeDilationComponent = "Arkansas.hpp AIndianaPlayerCharacter",
  EquippedWeapon = "Arkansas.hpp UEquipmentComponent",
  EquippedGadget = "Arkansas.hpp UEquipmentComponent",
  Name = "Arkansas.hpp UItem (an FLocString: OEIText.hpp StringTableID, StringID, StringTableName)",
  PrimaryMode = "Arkansas.hpp UWeapon (a UWeaponMode*)",
  FireMode = "Arkansas.hpp UFireMode (EFireMode); UFireMode derives URangedMode derives UWeaponMode",
  -- Read only with trigger_feel on (docs/trigger-feel.md); all four are in the run 5 dump.
  ShotTime = "Arkansas.hpp UFireMode (float)",
  ShotsPerBurst = "Arkansas.hpp UFireMode (uint8)",
  BurstDuration = "Arkansas.hpp UFireMode (float)",
  ChargeDuration = "Arkansas.hpp UFireMode (float)",
  AdaptiveTriggerData = "ArkansasAdaptiveTriggers.hpp UAdaptiveTriggerSettings (TSoftObjectPtr)",
  LightBarDataAsset = "ArkansasLightBar.hpp ULightBarSettings (TSoftObjectPtr)",
  CommonWeaponTriggerProfiles = "ArkansasAdaptiveTriggers.hpp UAdaptiveTriggerDataAsset (TMap<EAdaptiveTriggerMode, FWeaponTriggerProfiles>)",
  CustomWeaponTriggerProfiles = "ArkansasAdaptiveTriggers.hpp UAdaptiveTriggerDataAsset (TMap<FLocString, FWeaponTriggerProfiles>)",
  DefaultColour = "ArkansasLightBar.hpp UArkansasLightBarData (FColor)",
  DamageLightBarData = "ArkansasLightBar.hpp UArkansasLightBarData (TMap<EIndianaDamageType, FColor>)",
  LightBarStates = "ArkansasLightBar.hpp UArkansasLightBarData (TMap<ELightBarStateName, FLightBarStateData>)",
  XboxControllerData = "Arkansas.hpp UGlobalUIData (UIndianaUIControllerIconsData*)",
  SonyControllerData = "Arkansas.hpp UGlobalUIData (UIndianaUIControllerIconsData*)",
  PCMouseData = "Arkansas.hpp UGlobalUIData (UIndianaUIControllerIconsData*)",
}

-- The fire mode members the trigger program needs. BurstShotTimes (a TArray<float> on the same
-- class) is left out: how UE4SS exposes that array is untested.
M.feel_members = { "ShotTime", "ShotsPerBurst", "BurstDuration", "ChargeDuration" }

-- Struct fields read from the loaded assets.
M.struct_fields = {
  profile = { "ProfileType", "SlopeStartPos", "SlopeEndPos", "SlopeStartStrength", "SlopeEndStrength", "FeedbackPosition", "FeedbackStrength",
    "WeaponStartPos", "WeaponEndPos", "WeaponStrength", "VibrationPosition", "VibrationAmplitude", "VibrationFrequency",
    "MultiPosVibeFrequency", "Priority" },                 -- D11AdaptiveTriggers.hpp FAdaptiveTriggerProfile
  weapon_profiles = { "MainFireProfile", "AlternativeFireProfile" },    -- ArkansasAdaptiveTriggers.hpp FWeaponTriggerProfiles
  lightbar_state = { "PresentationEffect", "ColorCycleDuration" },     -- ArkansasLightBar.hpp FLightBarStateData
  lightbar_state_colours = { "BaseColour", "SecondaryColour" },         -- FColor { R, G, B, A }
  loc_string = { "StringTableID", "StringID", "StringTableName" },      -- OEIText.hpp FLocString
}

-- The only UFunctions ever called: zero-parameter getters. The live object dump shows each has
-- a ReturnValue and no other parameter. Format: function = { class that declares it, returns }.
M.callable = {
  IsReloading = { "Weapon", "bool" },
  IsHolstered = { "Weapon", "bool" },
  IsEmptyAndNeedsReload = { "Weapon", "bool" },  -- dump: ReturnValue (bool) is its only parameter
  GetStateOfBeing = { "HealthComponent", "EStateOfBeing" },
  IsTTDActive = { "TacticalTimeDilationComponent", "bool" },
  IsUsingNRayScanner = { "EquipmentComponent", "bool" },
  IsGadgetActivated = { "EquipmentComponent", "bool" },
}

-- Class-name fragments looked for in a class chain read from the game.
M.chain = {
  melee_mode = "MeleeMode",    -- UMeleeMode (Arkansas.hpp); dump: MeleeMode_Light_C
  fire_mode = "FireMode",      -- UFireMode; dump: FireMode_Handgun_C, FireMode_LongGun_C, FireMode_HeavyWeapon_C
  shield_gadget = "Gadget_Shield", -- Gadget_Shield.hpp UGadget_Shield_C
}

-- Header classes the probe lists members of, by full path (all dump-confirmed).
M.probe_classes = {
  "/Script/ArkansasAdaptiveTriggers.AdaptiveTriggerDataAsset", "/Script/ArkansasAdaptiveTriggers.AdaptiveTriggerSettings",
  "/Script/ArkansasLightBar.ArkansasLightBarData", "/Script/ArkansasLightBar.LightBarSettings",
  "/Script/Arkansas.GlobalUIData", "/Script/Arkansas.FireMode", "/Script/Arkansas.EquipmentComponent",
}

M.enums = {
  "/Script/D11AdaptiveTriggers.EAdaptiveTriggerProfileType", "/Script/ArkansasAdaptiveTriggers.EAdaptiveTriggerMode",
  "/Script/ArkansasAdaptiveTriggers.EPausedTriggerReason", "/Script/ArkansasLightBar.ELightBarEffectType",
  "/Script/ArkansasLightBar.ELightBarStateName", "/Script/Arkansas.EFireMode", "/Script/Arkansas.EStateOfBeing",
}

return M
