-- Every game-side name the mod touches, each with the SDK header (UE4SS C++ header dump of the
-- running game) and class it came from, and "dump" where the live object dump of a gameplay
-- session (run 5) also showed it. Nothing is here that neither source defines.
local M = {}

-- Classes looked up by short name with FindFirstOf / FindAllOf.
M.classes = {
  controller = "IndianaPlayerController",      -- Arkansas.hpp AIndianaPlayerController; dump: IndianaPlayerController_BP_C in gameplay
  trigger_asset = "AdaptiveTriggerDataAsset",  -- ArkansasAdaptiveTriggers.hpp UAdaptiveTriggerDataAsset
  lightbar_asset = "ArkansasLightBarData",     -- ArkansasLightBar.hpp UArkansasLightBarData
  -- Arkansas.hpp:25134 UIndianaGameUserSettings; dump: IndianaGameUserSettings_2147482548 in /Engine/Transient
  game_user_settings = "IndianaGameUserSettings",
  -- Arkansas.hpp:31764 UOwSettingsSubsystem : UOEISettingsSubsystem; dump 176653: SettingsSubsystem_C_2147482472.
  -- Both names, as the probe tries them: whether FindAllOf matches subclasses is not confirmed.
  settings_subsystem = { "SettingsSubsystem_C", "OwSettingsSubsystem" },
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
  -- Only with dev_give on (docs/lua-mod.md, "Giving items"). Arkansas.hpp:35461 UScripts; dump 160310 (the default object).
  scripts_library = "/Script/Arkansas.Default__Scripts",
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
  -- The game's own controller toggles; dump lines 59988, 59989, 59997 (BoolProperty, offsets 0x268, 0x280, 0x330).
  bControllerAdaptiveTriggersEnabled = "Arkansas.hpp:25147 UIndianaGameUserSettings (bool)",
  bControllerLightBarEnabled = "Arkansas.hpp:25148 UIndianaGameUserSettings (bool)",
  bControllerRumbleEnabled = "Arkansas.hpp:25156 UIndianaGameUserSettings (bool)",
  -- Gap 1 (menus, conversations, cutscenes). Arkansas.hpp:9956 AIndianaPlayerCharacter::FPVMesh (a
  -- USkeletalMeshComponent*, dump 61098; the live player's own FPVMesh and an ARK_P1P_AnimBP_C
  -- outered to it are in the dump at 471627 and 472027). Engine.hpp:9066 ACharacter::Mesh (dump 17950;
  -- CharacterMesh0 with ARK_PlayerCharacterTPV_AnimBP_C at 471606 and 471977). Engine.hpp:22819
  -- USkeletalMeshComponent::AnimScriptInstance (dump 5660). The three bools are on UFPVAnimInstance
  -- (Arkansas.hpp:22208 to 22210, dump 55526 to 55528); bIsInCinematicMode is on UPlayerTPVAnimInstance
  -- (Arkansas.hpp:33172, dump 68402).
  FPVMesh = "Arkansas.hpp:9956 AIndianaPlayerCharacter (USkeletalMeshComponent*)",
  Mesh = "Engine.hpp:9066 ACharacter (USkeletalMeshComponent*)",
  AnimScriptInstance = "Engine.hpp:22819 USkeletalMeshComponent (UAnimInstance*)",
  bIsInConversation = "Arkansas.hpp:22208 UFPVAnimInstance (bool)",
  bIsInPlayerConversation = "Arkansas.hpp:22209 UFPVAnimInstance (bool)",
  bIsInTerminalConversation = "Arkansas.hpp:22210 UFPVAnimInstance (bool)",
  bIsInCinematicMode = "Arkansas.hpp:33172 UPlayerTPVAnimInstance (bool)",
  -- Gap 3 (rechamber). All four on UFireMode, read from the PrimaryMode object the weapon group already
  -- holds: Arkansas.hpp:22425, 22427, 22428, 22429; dump 55210, 55212 to 55214.
  bRequiresReChamberOnFire = "Arkansas.hpp:22425 UFireMode (bool)",
  ReChamberTime = "Arkansas.hpp:22427 UFireMode (float, seconds)",
  bUseAlternateADSRechamberTime = "Arkansas.hpp:22428 UFireMode (bool)",
  ADSRechamberTime = "Arkansas.hpp:22429 UFireMode (float, seconds)",
  -- Gap 11 (poisoning, med kit). Arkansas.hpp:9994 AIndianaPlayerCharacter::MedKitComponent
  -- (UMedKitComponent*; dump 61140; the live one is at dump 471620's neighbours).
  MedKitComponent = "Arkansas.hpp:9994 AIndianaPlayerCharacter (UMedKitComponent*)",
  -- Gap 5a (blocking). Arkansas.hpp:9722 AIndianaCharacter::BlockComponent (dump 57720; the live one is
  -- at dump 471620) and Arkansas.hpp:16883 UBlockComponent::bBlocking (dump 48376).
  BlockComponent = "Arkansas.hpp:9722 AIndianaCharacter (UBlockComponent*)",
  bBlocking = "Arkansas.hpp:16883 UBlockComponent (bool)",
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
  -- Gap 11. Arkansas.hpp:24348 and :28912; dump 57299, 57300 and 64656, 64657: a float ReturnValue and nothing else.
  GetNormalizedRadToxicity = { "HealthComponent", "float" },
  GetCurrentToxicity = { "MedKitComponent", "float" },
  IsRechambering = { "Weapon", "bool" },  -- Arkansas.hpp:39748; dump 74683, 74684: ReturnValue (bool) is its only parameter
}

-- The only UFunction ever called with arguments, and only with dev_give on. UScripts is a UScriptLibrary,
-- so it is called on its default object. Arkansas.hpp:35568 GiveItemToPlayer(TSubclassOf<UItem> Item, int32 Count);
-- dump 71203-71205: a Function with a ClassProperty "Item" and an IntProperty "Count", no other parameter.
M.give = { library = "Scripts", fn = "GiveItemToPlayer" }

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
  -- The settings menu (docs/settings-integration.md); dump lines 59976, 66874, 66877, 71621.
  "/Script/Arkansas.IndianaGameUserSettings", "/Script/Arkansas.OwSettingsList", "/Script/Arkansas.OwSettingsSubsystem",
  "/Script/Arkansas.SettingsMenuWidget",
}

-- The settings menu's row list, read only by the probe (dump line 176554).
M.settings_list = "/Game/UI/Menus/SettingsMenu/CombinedSettingsList.CombinedSettingsList"

-- What the probe reads of the settings menu (docs/settings-integration.md, Level B). Properties are
-- read through game.read (reflection-checked); struct fields inside the walk are not.
M.settings_props = {
  CombinedSettingsList = "Arkansas.hpp:31760 UOwSettingsList (TArray<FCombinedSettingCategory>); :31785 UOwSettingsSubsystem (UOwSettingsList*)",
  HiddenTags = "Arkansas.hpp:31784 UOwSettingsSubsystem (TArray<FGameplayTag>); dump 66896",
  UserSettings = "Arkansas.hpp:36089 USettingsMenuWidget (TArray<UUserSetting*>)",
  DisplayUserSettings = "Arkansas.hpp:36090 USettingsMenuWidget (TArray<UUserSetting*>); dump 71691",
  RuntimeCombinedSettingsList = "Arkansas.hpp:36111 USettingsMenuWidget (UOwSettingsList*); dump 71724",
}
M.settings_fields = {
  category = { "SettingCategory", "SubcategoryGroups" },                  -- Arkansas.hpp:2051 FCombinedSettingCategory; dump 140379
  group = { "bUseSubcategoryEnum", "SubcategoryEnum", "SettingItemsInGroup" }, -- :2056 FCombinedSettingGroup; dump 140364
  item = { "SettingToBuild" },                                            -- :6557 FSettingItemToBuild; dump 140360
  setting = { "SettingType", "UserSettingToBuild", "SettingAssetToBuild" }, -- :6578 FSettingToBuild; dump 140349
  tag = { "TagName" },                                                    -- GameplayTags FGameplayTag
}

M.enums = {
  "/Script/D11AdaptiveTriggers.EAdaptiveTriggerProfileType", "/Script/ArkansasAdaptiveTriggers.EAdaptiveTriggerMode",
  "/Script/ArkansasAdaptiveTriggers.EPausedTriggerReason", "/Script/ArkansasLightBar.ELightBarEffectType",
  "/Script/ArkansasLightBar.ELightBarStateName", "/Script/Arkansas.EFireMode", "/Script/Arkansas.EStateOfBeing",
  "/Script/Arkansas.ECombinedSettingType", "/Script/Arkansas.ESettingSubcategory",
}

return M
