package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local F = require("fakes")
local log = require("ow2ds.log")
local game_mod = require("ow2ds.game")
local bc_mod = require("ow2ds.breadcrumb")
local modes = require("ow2ds.modes")

local printed = {}
local L = log.new{ print = function(m) printed[#printed + 1] = m end, level = "debug" }
local function logged(s) for _, m in ipairs(printed) do if m:find(s, 1, true) then return true end end return false end

-- in-memory file system for the breadcrumb, recording every crumb written
local crumbs, files = {}, {}
local function open(path, mode)
  if mode == "r" then if files[path] == nil then return nil end; return { read = function() return files[path] end, close = function() end } end
  files[path] = ""
  local h = { pos = 0 }
  function h:seek(_, off) self.pos = off or 0 end
  function h:write(s)
    local cur = files[path]
    files[path] = cur:sub(1, self.pos) .. s .. cur:sub(self.pos + #s + 1)
    if path:find("breadcrumb", 1, true) then crumbs[#crumbs + 1] = s:match("^%s*(.-)%s*$") end
    return self
  end
  function h:flush() end
  function h:close() end
  return h
end
local function crumb_ids() local t = {}; for _, c in ipairs(crumbs) do t[#t + 1] = (c:match("^([^|]*)")) end return t end

-- the world: classes, with real header names ---------------------------------------------------
local U = {}
local function mode_cls(leaf) -- FireMode_Handgun_C > FireMode_Base_C > FireMode > RangedMode > WeaponMode
  local wm = F.class("Class /Script/Arkansas.WeaponMode", {})
  local rm = F.class("Class /Script/Arkansas.RangedMode", {}, wm)
  local fm = F.class("Class /Script/Arkansas.FireMode", { { "FireMode", "EnumProperty" }, { "bRequiresReChamberOnFire", "BoolProperty" }, { "ReChamberTime", "FloatProperty" },
    { "bUseAlternateADSRechamberTime", "BoolProperty" }, { "ADSRechamberTime", "FloatProperty" } }, rm)
  local base = F.class("BlueprintGeneratedClass /Game/Blueprints/WEAP/WeaponModes/FireMode_Base.FireMode_Base_C", {}, fm)
  return F.class("BlueprintGeneratedClass /Game/Blueprints/WEAP/WeaponModes/Variants/" .. leaf .. "." .. leaf, {}, base)
end
local function melee_cls()
  local wm = F.class("Class /Script/Arkansas.WeaponMode", {})
  local mm = F.class("Class /Script/Arkansas.MeleeMode", {}, wm)
  return F.class("BlueprintGeneratedClass /Game/Blueprints/WEAP/WeaponModes/MeleeMode_Light.MeleeMode_Light_C", {}, mm)
end
local weapon_cls = F.class("Class /Script/Arkansas.Weapon", { { "Name", "StructProperty" }, { "PrimaryMode", "ObjectProperty" } }, nil, { "IsReloading", "IsHolstered", "IsEmptyAndNeedsReload", "IsRechambering" })
local equip_cls = F.class("Class /Script/Arkansas.EquipmentComponent", { { "EquippedWeapon", "ObjectProperty" }, { "EquippedGadget", "ObjectProperty" } }, nil, { "IsUsingNRayScanner", "IsGadgetActivated" })
local health_cls = F.class("Class /Script/Arkansas.HealthComponent", {}, nil, { "GetStateOfBeing", "GetNormalizedRadToxicity" })
local medkit_cls = F.class("Class /Script/Arkansas.MedKitComponent", {}, nil, { "GetCurrentToxicity" })
local ttd_cls = F.class("Class /Script/Arkansas.TacticalTimeDilationComponent", {}, nil, { "IsTTDActive" })
local pawn_cls = F.class("BlueprintGeneratedClass /Game/IndianaPlayerCharacter_BP.IndianaPlayerCharacter_BP_C", { { "EquipmentComponent", "ObjectProperty" }, { "HealthComponent", "ObjectProperty" }, { "TacticalTimeDilationComponent", "ObjectProperty" },
  { "FPVMesh", "ObjectProperty" }, { "Mesh", "ObjectProperty" }, { "MedKitComponent", "ObjectProperty" }, { "BlockComponent", "ObjectProperty" } })
local block_cls = F.class("Class /Script/Arkansas.BlockComponent", { { "bBlocking", "BoolProperty" } })
local skel_cls = F.class("Class /Script/Engine.SkeletalMeshComponent", { { "AnimScriptInstance", "ObjectProperty" } })
-- ARK_P1P_AnimBP_C derives from /Script/Arkansas.FPVAnimInstance (dump: sps of the blueprint class)
local fpv_anim_cls = F.class("BlueprintGeneratedClass /Game/Blueprints/Player/Animation/ARK_P1P_AnimBP.ARK_P1P_AnimBP_C", {},
  F.class("Class /Script/Arkansas.FPVAnimInstance", { { "bIsInConversation", "BoolProperty" }, { "bIsInPlayerConversation", "BoolProperty" }, { "bIsInTerminalConversation", "BoolProperty" } }))
local tpv_anim_cls = F.class("BlueprintGeneratedClass /Game/Blueprints/Player/Animation/ARK_PlayerCharacterTPV_AnimBP.ARK_PlayerCharacterTPV_AnimBP_C", {},
  F.class("Class /Script/Arkansas.PlayerTPVAnimInstance", { { "bIsInCinematicMode", "BoolProperty" } }))
local pc_cls = F.class("BlueprintGeneratedClass /Game/IndianaPlayerController_BP.IndianaPlayerController_BP_C", { { "Pawn", "ObjectProperty" } })
local ws_cls = F.class("Class /Script/Arkansas.IndianaWorldSettings", { { "PauserPlayerState", "ObjectProperty" } })

local accessed = {}  -- every property or function touched, by name
local function obj(path, cls, data)
  local proxy = {}
  local real = F.object(data, { path = path, cls = cls })
  return setmetatable(proxy, { __index = function(_, k) accessed[#accessed + 1] = k; return real[k] end, __newindex = function() error("a read-only test object was written") end })
end

local NULL = F.object({}, { path = "None", cls = pc_cls, invalid = true })  -- a null object pointer

local function world(over)
  over = over or {}
  local w = { reloading = false, holstered = false, empty = false, rechambering = false, state = 0, ttd = false, nray = false, gadget_active = false, paused = false, fire_mode = 4 }
  w.weapon = obj("Weapon_PI_Standard_C /Game/Maps/L.L:PersistentLevel.Pawn.Inventory.Weapon_PI_Standard_C_0", weapon_cls, {
    Name = { StringTableID = 7, StringID = 99, StringTableName = "Items" },
    PrimaryMode = obj("FireMode_Handgun_C /Game/.../FireMode_Hndgn_C_0", over.mode_cls or mode_cls("FireMode_Handgun_C"), over.mode_data or { FireMode = over.fire_mode or 4 }),
    IsRechambering = function() return w.rechambering end,
    IsReloading = function() return w.reloading end, IsHolstered = function() return w.holstered end,
    IsEmptyAndNeedsReload = function() return w.empty end,
  })
  w.equip = obj("PlayerEquipmentComponent /Game/.../PlayerEquipment", equip_cls, {
    EquippedWeapon = (not over.no_weapon) and w.weapon or nil,
    EquippedGadget = obj("Gadget_Shield_C /Game/.../Gadget", F.class("BlueprintGeneratedClass /Game/Gadget_Shield.Gadget_Shield_C", {}, F.class("Class /Script/Arkansas.GadgetShield", {})), {}),
    IsUsingNRayScanner = function() return w.nray end, IsGadgetActivated = function() return w.gadget_active end,
  })
  w.rad, w.tox, w.now = 0, 10, 0
  w.health = obj("HealthComponent /Game/.../Health", health_cls, { GetStateOfBeing = function() return w.state end, GetNormalizedRadToxicity = function() return w.rad end })
  w.blocking = false
  w.block = obj("BlockComponent /Game/.../Block", block_cls, setmetatable({}, { __index = function(_, k) if k == "bBlocking" then return w.blocking end end }))
  w.medkit = obj("MedKitComponent /Game/.../MedKit", medkit_cls, { GetCurrentToxicity = function() return w.tox end })
  w.ttdc = obj("TacticalTimeDilationComponent /Game/.../TTD", ttd_cls, { IsTTDActive = function() return w.ttd end })
  w.conv, w.pconv, w.tconv, w.cine = false, false, false, false
  -- booleans read live, as the game would change them
  local fpv_live = setmetatable({}, { __index = function(_, k)
    if k == "bIsInConversation" then return w.conv elseif k == "bIsInPlayerConversation" then return w.pconv elseif k == "bIsInTerminalConversation" then return w.tconv end
  end })
  w.tpv_live = setmetatable({}, { __index = function(_, k) if k == "bIsInCinematicMode" then return w.cine end return nil end })
  w.fpv_obj = obj("FPVMesh /Game/.../FPVMesh", skel_cls, { AnimScriptInstance = over.no_fpv_anim and NULL or obj("ARK_P1P_AnimBP_C /Game/.../FPVMesh.ARK_P1P_AnimBP_C_0", fpv_anim_cls, setmetatable({}, { __index = function(_, k) return fpv_live[k] end })) })
  w.tpv_obj = obj("CharacterMesh0 /Game/.../CharacterMesh0", skel_cls, { AnimScriptInstance = obj("ARK_PlayerCharacterTPV_AnimBP_C /Game/.../CharacterMesh0.ARK_PlayerCharacterTPV_AnimBP_C_0", tpv_anim_cls, setmetatable({}, { __index = function(_, k) return w.tpv_live[k] end })) })
  w.pawn = obj("IndianaPlayerCharacter_BP_C /Game/Maps/L.L:PersistentLevel.Pawn", pawn_cls, { EquipmentComponent = w.equip, HealthComponent = w.health, TacticalTimeDilationComponent = w.ttdc, FPVMesh = w.fpv_obj, Mesh = w.tpv_obj, MedKitComponent = w.medkit, BlockComponent = w.block })
  w.pc = obj("IndianaPlayerController_BP_C /Game/Maps/L.L:PersistentLevel.PC", pc_cls, { Pawn = w.pawn })
  w.ws = obj("IndianaWorldSettings /Game/Maps/L.L:PersistentLevel.IndianaWorldSettings", ws_cls, { PauserPlayerState = NULL })
  w.ue = {
    FindFirstOf = function(c) if c == "IndianaPlayerController" and not over.no_pc then return w.pc end end,
    FindAllOf = function(c) if c == "IndianaWorldSettings" then return { w.ws } end return {} end,
  }
  return w
end

local function make(w, deny, extra)
  crumbs, files, printed = {}, {}, {}
  if deny then files["D/ow2ds_denylist.txt"] = deny end
  local bc = bc_mod.new{ open = open, dir = "D/", log = L }
  bc:start()
  local env = { ue = w.ue, log = L, bc = bc, clock = function() return w.now or 0 end }
  for k, v in pairs(extra or {}) do env[k] = v end
  local g = game_mod.new(env)
  return g, bc
end

-- trigger data as the loader produces it
local datatables = require("ow2ds.datatables")
local P_SEMI = { ProfileType = 4, WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 }
local P_AIM = { ProfileType = 2, FeedbackPosition = 3, FeedbackStrength = 2 }
local P_CUSTOM = { ProfileType = 3, VibrationPosition = 1, VibrationAmplitude = 2, VibrationFrequency = 3 }
local trig = datatables.triggers{
  common = { { key = 5, value = { MainFireProfile = P_SEMI, AlternativeFireProfile = P_AIM } }, { key = 1, value = { MainFireProfile = P_AIM } } },
  custom = { { key = { StringTableID = 7, StringID = 99, StringTableName = "Items" }, value = { MainFireProfile = P_CUSTOM } } },
}

-- helper: a game whose loaded data is injected (the loader has its own test below)
local function with_data(g, d) local data = g.data(); for k, v in pairs(d) do data[k] = v end end

-- 1. release group: pause, reload, holster, death ---------------------------------------------------
do
  local w = world()
  local g = make(w)
  local s = g.group_release((g.controller()))
  H.eq(s.reloading, false, "not reloading"); H.eq(s.holstered, false, "not holstered"); H.eq(s.dead, false, "healthy"); H.eq(s.empty, false, "magazine not empty"); H.eq(s.paused, nil, "pause is not read")
  w.reloading, w.holstered, w.state, w.empty = true, true, 4, true
  s = g.group_release((g.controller()))
  H.eq(s.reloading, true, "reloading"); H.eq(s.holstered, true, "holstered"); H.eq(s.dead, true, "Dead"); H.eq(s.empty, true, "IsEmptyAndNeedsReload")
  w.state = 2; H.eq(g.group_release((g.controller())).dead, true, "Downed counts as dead"); w.state = 1; H.eq(g.group_release((g.controller())).dead, false, "GoingDown does not")
  local ids = crumb_ids()
  local seen = {}; for _, id in ipairs(ids) do seen[id] = true end
  for _, id in ipairs{ "release.empty", "player.pcname", "player.pc", "player.pawn", "player.equip", "player.weapon", "release.reloading", "release.holstered", "release.health", "release.state" } do
    H.truthy(seen[id], "breadcrumb written before step " .. id)
  end
  -- the world settings are never looked up: FindAllOf on a world-owned class crashed a level load
  local asked_for_world_settings = false
  local wq = world(); local old = wq.ue.FindAllOf
  wq.ue.FindAllOf = function(c) if c == "IndianaWorldSettings" then asked_for_world_settings = true end return old(c) end
  local gq = make(wq); gq.group_release((gq.controller())); gq.group_weapon((gq.controller())); gq.group_lightbar((gq.controller()))
  H.eq(asked_for_world_settings, false, "no FindAllOf of the world settings class")
  local ids_q = {}; for _, id in ipairs(crumb_ids()) do ids_q[id] = true end
  H.eq(ids_q["release.pauser"], nil, "no pause step exists")
  -- the controller: its full name is its identity, found once and handed to the groups
  local pcx, idx = gq.controller()
  H.eq(pcx, wq.pc, "controller found"); H.truthy(idx and idx:find("IndianaPlayerController_BP_C", 1, true), "identity is its full name")
  H.eq(select("#", make(world{ no_pc = true }).controller()), 1, "no controller: nil")
  -- no player: nothing held
  local w2 = world{ no_pc = true }
  local g2 = make(w2)
  local s2 = g2.group_release((g2.controller()))
  H.eq(s2.reloading, false, "no player: not reloading"); H.eq(s2.dead, false, "no player: not dead")
  -- no weapon: not reloading, not holstered
  local w3 = world{ no_weapon = true }
  local s3 = (function() local gg = make(w3); return gg.group_release((gg.controller())) end)()
  H.eq(s3.reloading, false, "no weapon: not reloading"); H.eq(s3.holstered, false, "no weapon: not holstered")
end

-- 1b. pause group: conversation and cutscene, reached from the pawn's two meshes ------------------------------
do
  local w = world()
  local g = make(w)
  local s = g.group_pause((g.controller()), { cinematic = true })
  H.eq(s.paused, false, "no conversation, no cutscene: not paused")
  -- bIsInConversation is set through ordinary play on PC (ow2ds.log, 2026-12-12, T37), so it is read and
  -- logged but holds nothing.
  w.conv = true; H.eq(g.group_pause((g.controller()), { cinematic = true }).paused, false, "UFPVAnimInstance.bIsInConversation alone does not pause")
  H.truthy(logged("pause: none of the flags is set (bIsInConversation is set, not used)"), "logs the ignored flag by name")
  w.pconv = true; H.eq(g.group_pause((g.controller()), { cinematic = true }).paused, true, "bIsInPlayerConversation with it")
  H.truthy(logged("pause: held by bIsInPlayerConversation (bIsInConversation is set, not used)"), "logs which flag holds the pause")
  w.conv, w.pconv = false, true; H.eq(g.group_pause((g.controller()), { cinematic = true }).paused, true, "bIsInPlayerConversation")
  w.pconv, w.tconv = false, true; H.eq(g.group_pause((g.controller()), { cinematic = true }).paused, true, "bIsInTerminalConversation")
  w.tconv, w.cine = false, true; H.eq(g.group_pause((g.controller()), { cinematic = true }).paused, true, "UPlayerTPVAnimInstance.bIsInCinematicMode")
  H.eq(g.group_pause((g.controller()), { cinematic = false }).paused, false, "the cinematic read is off when its flag is off")
  w.cine = false
  H.eq(g.group_pause((g.controller()), { cinematic = true }).paused, false, "back to play")
  local seen = {}; for _, id in ipairs(crumb_ids()) do seen[id] = true end
  for _, id in ipairs{ "pause.fpvmesh", "pause.fpvanim", "pause.conv", "pause.pconv", "pause.tconv", "pause.mesh", "pause.tpvanim", "pause.cine" } do
    H.truthy(seen[id], "breadcrumb written before step " .. id)
  end
  -- an unreadable anim instance says nothing, so the last value stands
  local w2 = world{ no_fpv_anim = true }
  local g2 = make(w2)
  H.eq(g2.group_pause((g2.controller()), { cinematic = false }).paused, nil, "no anim instance: unknown")
  w2.cine = true
  H.eq(g2.group_pause((g2.controller()), { cinematic = true }).paused, true, "the cutscene still reads without the first-person instance")
  -- unreadable for three polls in a row with the player present: let go
  local w6 = world{ no_fpv_anim = true }
  local g6 = make(w6)
  H.eq(g6.group_pause((g6.controller()), { cinematic = false }).paused, nil, "unreadable once: unknown")
  H.eq(g6.group_pause((g6.controller()), { cinematic = false }).paused, nil, "twice")
  H.eq(g6.group_pause((g6.controller()), { cinematic = false }).paused, false, "three times: let go")
  -- no player: not paused
  local g3 = make(world{ no_pc = true })
  H.eq(g3.group_pause((g3.controller())).paused, nil, "no controller: nothing to say")
  -- a crash in the conversation step disables only that step
  local w4 = world(); w4.conv = true
  local g4 = make(w4, "pause.conv\n")
  H.eq(g4.group_pause((g4.controller()), { cinematic = true }).paused, false, "a denied step reads as unknown; the others still answer")
  -- no world settings, no FindAllOf
  local asked = false
  local w5 = world(); local old = w5.ue.FindAllOf; w5.ue.FindAllOf = function(c) asked = true; return old(c) end
  local g5 = make(w5); g5.group_pause((g5.controller()), { cinematic = true })
  H.eq(asked, false, "no FindAllOf in the pause group")
end

-- 1c. rechamber: found by the weapon group, followed by its own fast group ---------------------------------------
do
  local function setup(mode_data, flag, deny)
    local w = world{ mode_data = mode_data }
    crumbs, files, printed = {}, {}, {}
    if deny then files["D/ow2ds_denylist.txt"] = deny end
    local bc = bc_mod.new{ open = open, dir = "D/", log = L }; bc:start()
    return w, game_mod.new{ ue = w.ue, log = L, bc = bc, clock = function() return 0 end, rechamber = flag ~= false }
  end
  local tactical = { FireMode = 4, bRequiresReChamberOnFire = true, ReChamberTime = 0.82, bUseAlternateADSRechamberTime = false, ADSRechamberTime = 0 }
  local w, g = setup(tactical)
  H.eq(g.watching_rechamber(), false, "nothing is followed before the weapon group has run")
  local s = g.group_weapon((g.controller()))
  H.eq(g.watching_rechamber(), true, "a 0.82 s rechamber weapon is followed")
  H.eq(s.rechambering, nil, "the weapon group leaves the live value to the fast group")
  H.eq(g.group_rechamber((g.controller())).rechambering, false, "ready")
  w.rechambering = true
  H.eq(g.group_rechamber((g.controller())).rechambering, true, "IsRechambering")
  local seen = {}; for _, id in ipairs(crumb_ids()) do seen[id] = true end
  for _, id in ipairs{ "weapon.rechamber.req", "weapon.rechamber.time", "weapon.rechamber.altads", "weapon.rechamber.adstime", "rechamber.state" } do
    H.truthy(seen[id], "breadcrumb written before step " .. id)
  end
  g.level_changed()
  H.eq(g.watching_rechamber(), false, "a level change drops the watch until the weapon is read again")
  H.eq(next(g.group_rechamber((g.controller()))), nil, "and the fast group reads nothing")
  -- a short cycle, a weapon that does not rechamber, and a read that fails: not followed, and a stuck state is cleared
  for _, case in ipairs{
    { { FireMode = 4, bRequiresReChamberOnFire = true, ReChamberTime = 0.5 }, "0.5 s" },
    { { FireMode = 4, bRequiresReChamberOnFire = false, ReChamberTime = 2 }, "does not rechamber" },
    { { FireMode = 4 }, "members unreadable" },
  } do
    local w2, g2 = setup(case[1])
    local s2 = g2.group_weapon((g2.controller()))
    H.eq(g2.watching_rechamber(), false, "not followed: " .. case[2])
    H.eq(s2.rechambering, false, "and not held: " .. case[2])
  end
  -- the flag off: nothing is read for it
  local w3, g3 = setup(tactical, false)
  local s3 = g3.group_weapon((g3.controller()))
  H.eq(g3.watching_rechamber(), false, "flag off: not followed")
  local ids3 = {}; for _, id in ipairs(crumb_ids()) do ids3[id] = true end
  H.eq(ids3["weapon.rechamber.req"], nil, "flag off: the mode's rechamber members are not read")
  -- a denied step is a fail-safe off
  local w4, g4 = setup(tactical, true, "weapon.rechamber.time\n")
  g4.group_weapon((g4.controller()))
  H.eq(g4.watching_rechamber(), false, "a denied read means not followed")
end

-- 1d. light bar: radiation exposure and med kit use ----------------------------------------------------------------
do
  local states = {
    ZyraniumPoisoning = { PresentationEffect = 1, BaseColour = { R = 120, G = 126, B = 57 }, SecondaryColour = { R = 0, G = 0, B = 0 }, ColorCycleDuration = 0.5 },
    MedKit = { PresentationEffect = 2, ColorCycleDuration = 0.2 },
    TacticleTimeDilation = { PresentationEffect = 1, BaseColour = { R = 248, G = 112, B = 234 }, SecondaryColour = { R = 0, G = 0, B = 0 }, ColorCycleDuration = 0.5 },
  }
  local w = world()
  local g = make(w, nil, { lightbar_poison = true, lightbar_medkit = true })
  with_data(g, { lightbar = { states = states, damage = {} } })
  local function bars() return g.group_lightbar((g.controller())).bars end
  H.eq(next(bars()), nil, "healthy: no state")
  w.rad = 0.3; local b = bars()
  H.eq(b.ZyraniumPoisoning.ColorCycleDuration, 0.67, "radiation exposure shows ZyraniumPoisoning, its 0.5 s cycle stretched to the guide's limit")
  H.eq(b.ZyraniumPoisoning.BaseColour, states.ZyraniumPoisoning.BaseColour, "with the game's colour")
  H.eq(states.ZyraniumPoisoning.ColorCycleDuration, 0.5, "the loaded data is not changed")
  H.truthy(logged("shown every 0.67 s"), "the stretch is logged")
  w.rad = 0; H.eq(bars().ZyraniumPoisoning, nil, "clear again")
  -- med kit: a rise in the toxicity
  w.now = 100; H.eq(bars().MedKit, nil, "the first toxicity reading is a baseline")
  w.now, w.tox = 101, 20; b = bars()
  H.eq(b.MedKit.ColorCycleDuration, 0.67, "a toxicity rise shows MedKit, its 0.2 s rainbow stretched")
  w.now = 102; H.truthy(bars().MedKit, "held")
  w.now = 104; H.eq(bars().MedKit, nil, "and gone after the hold")
  w.now, w.tox = 105, 21; H.truthy(bars().MedKit, "another dose")
  g.level_changed(); w.now, w.tox = 106, 90; H.eq(bars().MedKit, nil, "after a level change the first reading is a baseline again (the hold is dropped)")
  -- time dilation is not stretched: it was confirmed in play as it is
  w.ttd = true; H.eq(bars().TacticleTimeDilation, states.TacticleTimeDilation, "time dilation is passed through unchanged")
  local seen = {}; for _, id in ipairs(crumb_ids()) do seen[id] = true end
  for _, id in ipairs{ "lightbar.rad", "lightbar.medkitcomp", "lightbar.toxicity" } do H.truthy(seen[id], "breadcrumb written before step " .. id) end
  -- each has its own flag and its own step
  local wf = world(); wf.rad = 0.9; wf.tox = 10
  local g3 = make(wf, nil, { lightbar_poison = false, lightbar_medkit = false }); with_data(g3, { lightbar = { states = states, damage = {} } })
  H.eq(next(g3.group_lightbar((g3.controller())).bars), nil, "both flags off: neither is read")
  local ids = {}; for _, id in ipairs(crumb_ids()) do ids[id] = true end
  H.eq(ids["lightbar.rad"], nil, "flag off: the radiation getter is not called"); H.eq(ids["lightbar.toxicity"], nil, "flag off: the toxicity getter is not called")
  -- a crash in the radiation step disables only that
  local wd = world(); wd.rad = 0.9; wd.tox = 10
  local gd = make(wd, "lightbar.rad\n", { lightbar_poison = true, lightbar_medkit = true }); with_data(gd, { lightbar = { states = states, damage = {} } })
  wd.now = 1; gd.group_lightbar((gd.controller())); wd.now, wd.tox = 2, 30
  local bd = gd.group_lightbar((gd.controller())).bars
  H.eq(bd.ZyraniumPoisoning, nil, "a denied radiation step shows nothing"); H.truthy(bd.MedKit, "while the med kit still works")
  -- no data for the state: nothing shown
  local wn = world(); wn.rad = 0.9
  local gn = make(wn, nil, { lightbar_poison = true }); with_data(gn, { lightbar = { states = {}, damage = {} } })
  H.eq(next(gn.group_lightbar((gn.controller())).bars), nil, "no data for the state: no bar")
end

-- 1e. blocking: UBlockComponent.bBlocking ------------------------------------------------------------------------
do
  local w = world()
  local g = make(w)
  H.eq(g.group_block((g.controller())).blocking, false, "not blocking")
  w.blocking = true; H.eq(g.group_block((g.controller())).blocking, true, "bBlocking")
  local seen = {}; for _, id in ipairs(crumb_ids()) do seen[id] = true end
  for _, id in ipairs{ "block.comp", "block.flag" } do H.truthy(seen[id], "breadcrumb written before step " .. id) end
  local g2 = make(world{ no_pc = true }); H.eq(g2.group_block((g2.controller())).blocking, false, "no controller: not blocking, so a block cannot outlive the player")
  local w3 = world(); w3.blocking = true
  local g3 = make(w3, "block.flag\n"); H.eq(g3.group_block((g3.controller())).blocking, nil, "a denied step reads as unknown")
  local wm = world{ mode_cls = (function() local wmc = F.class("Class /Script/Arkansas.WeaponMode", {}); local mm = F.class("Class /Script/Arkansas.MeleeMode", {}, wmc); return F.class("BlueprintGeneratedClass /Game/MeleeMode_Light.MeleeMode_Light_C", {}, mm) end)() }
  local gm = make(wm)
  H.eq(gm.group_weapon((gm.controller())).weapon.melee, true, "a melee mode marks the weapon melee")
  local gr = make(world())
  H.eq(gr.group_weapon((gr.controller())).weapon.melee, false, "a ranged weapon is not melee")
end

-- 2. weapon group: fire mode to profiles, custom by name, melee ---------------------------------------------
do
  local w = world()
  local g = make(w)
  local s = g.group_weapon((g.controller()))
  H.eq(s.weapon_known, true, "known"); H.eq(s.weapon.fire, nil, "no data loaded: no profile")
  H.truthy(logged("waiting on data"), "logs that triggers wait on data")
  with_data(g, { triggers = trig })
  w.weapon_name = nil
  -- the weapon's Name is a custom key in this fixture, so it wins
  s = g.group_weapon((g.controller()))
  H.eq(s.weapon.fire, P_CUSTOM, "custom entry by FLocString wins")
  -- a weapon without a custom entry: EFireMode.SemiAutomatic (4) -> SemiAutomatic -> common[5]
  local w2 = world(); w2.weapon = obj("Weapon_X_C /x", weapon_cls, { Name = { StringTableID = 1, StringID = 1, StringTableName = "Other" }, PrimaryMode = obj("m", mode_cls("FireMode_LongGun_C"), { FireMode = 4 }) })
  w2.equip = obj("PlayerEquipmentComponent /x", equip_cls, { EquippedWeapon = w2.weapon })
  w2.pawn = obj("Pawn /x", pawn_cls, { EquipmentComponent = w2.equip }); w2.pc = obj("PC /x", pc_cls, { Pawn = w2.pawn })
  local g2 = make(w2); with_data(g2, { triggers = trig })
  s = g2.group_weapon((g2.controller()))
  H.eq(s.weapon.fire, P_SEMI, "SemiAutomatic main profile for the right trigger"); H.eq(s.weapon.aim, P_AIM, "alternative profile for the left trigger")
  H.eq(s.weapon.id, "Weapon_X_C /x", "weapon id is its full name")
  -- melee
  local w3 = world(); w3.weapon = obj("Weapon_Blade_C /x", weapon_cls, { Name = { StringTableID = 2, StringID = 2, StringTableName = "Other" }, PrimaryMode = obj("m", melee_cls(), {}) })
  w3.equip = obj("E /x", equip_cls, { EquippedWeapon = w3.weapon }); w3.pawn = obj("Pawn /x", pawn_cls, { EquipmentComponent = w3.equip }); w3.pc = obj("PC /x", pc_cls, { Pawn = w3.pawn })
  local g3 = make(w3); with_data(g3, { triggers = trig })
  s = g3.group_weapon((g3.controller()))
  H.eq(s.weapon.fire, P_AIM, "a melee mode object maps to the Melee entry (common[1])")
  -- no weapon: known, nothing equipped
  s = (function() local gg = make(world{ no_weapon = true }); return gg.group_weapon((gg.controller())) end)()
  H.eq(s.weapon_known, true, "no weapon is a known state"); H.eq(s.weapon, nil, "nothing equipped")
  s = (function() local gg = make(world{ no_pc = true }); return gg.group_weapon((gg.controller())) end)()
  H.eq(s.weapon, nil, "no player controller: nothing equipped")
  local seen = {}; for _, id in ipairs(crumb_ids()) do seen[id] = true end
end

-- 3. light bar group ------------------------------------------------------------------------------------
do
  local w = world()
  local g = make(w)
  local states = { TacticleTimeDilation = { PresentationEffect = 1 }, NRayScanner = { PresentationEffect = 0 }, ShieldProjector = { PresentationEffect = 0 } }
  with_data(g, { lightbar = { states = states, damage = {} } })
  H.eq(next(g.group_lightbar((g.controller())).bars), nil, "nothing active")
  w.ttd = true; H.eq(g.group_lightbar((g.controller())).bars.TacticleTimeDilation, states.TacticleTimeDilation, "time dilation")
  w.ttd, w.nray, w.gadget_active = false, true, true; local b = g.group_lightbar((g.controller())).bars
  H.eq(b.NRayScanner, states.NRayScanner, "N-ray scanner"); H.eq(b.ShieldProjector, nil, "not the shield while the scanner is active")
  w.nray = false; H.eq(g.group_lightbar((g.controller())).bars.ShieldProjector, states.ShieldProjector, "an active gadget whose class is the shield gadget")
  w.gadget_active = false; H.eq(next(g.group_lightbar((g.controller())).bars), nil, "inactive again")
  H.eq(next((function() local gg = make(world{ no_pc = true }); return gg.group_lightbar((gg.controller())) end)().bars), nil, "no player")
end

-- 4. denylist: a step that killed a previous run is skipped and nothing else is -------------------------------
do
  local w = world()
  local g = make(w, "weapon.firemode\n")
  with_data(g, { triggers = trig })
  local w2 = world(); w2.weapon = obj("Weapon_X_C /x", weapon_cls, { Name = { StringTableID = 1, StringID = 1, StringTableName = "Other" }, PrimaryMode = obj("m", mode_cls("FireMode_LongGun_C"), { FireMode = 4 }) })
  w2.equip = obj("E /x", equip_cls, { EquippedWeapon = w2.weapon }); w2.pawn = obj("Pawn /x", pawn_cls, { EquipmentComponent = w2.equip }); w2.pc = obj("PC /x", pc_cls, { Pawn = w2.pawn })
  local g2 = make(w2, "weapon.firemode\n"); with_data(g2, { triggers = trig })
  local s = g2.group_weapon((g2.controller()))
  H.eq(s.weapon.fire, nil, "FireMode is never read when its step is denied, so no profile")
  H.truthy(s.weapon.id ~= nil, "the other steps still ran")
  local w3 = world(); local g3 = make(w3, "release.reloading\n")
  local r = g3.group_release((g3.controller()))
  H.eq(r.reloading, nil, "a denied step reports nothing"); H.eq(r.holstered, false, "its neighbours still run")
end

-- 5. reads refuse what the class does not declare, and the placeholder ------------------------------------------
do
  local w = world()
  local g = make(w)
  local v, status = g.read("t.a", w.pawn, "Health")
  H.eq(v, nil, "a property the class lacks is not read"); H.eq(status, "absent", "status absent")
  v, status = g.read("t.b", w.pawn, "EquipmentComponent")
  H.eq(v, w.equip, "a reflected property is read"); H.eq(status, "ok", "ok")
  H.eq(g.call0("t.c", w.weapon, "IsReloading"), false, "an allowlisted getter on a class that declares it")
  H.eq(g.call0("t.d", w.weapon, "GetCurrentAmmoCount"), nil, "not on the allowlist")
  H.eq(g.call0("t.e", w.health, "IsReloading"), nil, "allowlisted, but this class does not declare it")
  local before = #accessed
  g.read("t.f", obj("x", F.class("Class /x", {}), {}), "EquipmentComponent")
  local touched_member = false
  for i = before + 1, #accessed do if accessed[i] == "EquipmentComponent" then touched_member = true end end
  H.eq(touched_member, false, "the member of an unreflected-name object is never indexed")
  local blind = F.object({ Pawn = 1 }, { path = "x", cls = nil })
  v, status = g.read("t.g", blind, "Pawn")
  H.eq(status, "unreflected", "a class that cannot be reflected is not read at all"); H.eq(v, nil, "no value")
  H.eq((g.read("t.h", nil, "Pawn")), nil, "nil object")
  H.eq((g.read("t.i", F.object({}, { path = "x", cls = pc_cls, invalid = true }), "Pawn")), nil, "invalid object")
end

-- 6. data loading: once, into plain tables, never touched again ---------------------------------------------------------
do
  local reads = 0
  local function counting(o) return setmetatable({}, { __index = function(_, k) reads = reads + 1; return o[k] end }) end
  local struct = function(t) return t end
  local function map(entries) return { ForEach = function(self, cb) for _, e in ipairs(entries) do if cb(e[1], e[2]) then return end end end } end
  local weapon_profiles = { MainFireProfile = { ProfileType = 4, WeaponStartPos = 3, WeaponEndPos = 5, WeaponStrength = 4, Priority = 1 }, AlternativeFireProfile = { ProfileType = 2, FeedbackPosition = 3, FeedbackStrength = 1 } }
  local asset_cls = F.class("Class /Script/ArkansasAdaptiveTriggers.AdaptiveTriggerDataAsset", { { "CommonWeaponTriggerProfiles", "MapProperty" }, { "CustomWeaponTriggerProfiles", "MapProperty" } })
  local asset = F.object({
    CommonWeaponTriggerProfiles = map{ { { get = function() return 5 end }, { get = function() return weapon_profiles end } } },
    CustomWeaponTriggerProfiles = map{ { { get = function() return { StringTableID = 7, StringID = 99, StringTableName = "Items" } end }, { get = function() return weapon_profiles end } } },
  }, { path = "AdaptiveTriggerDataAsset /Game/Data/Profiles.Profiles", cls = asset_cls })
  local bar_cls = F.class("Class /Script/ArkansasLightBar.ArkansasLightBarData", { { "DefaultColour", "StructProperty" }, { "LightBarStates", "MapProperty" }, { "DamageLightBarData", "MapProperty" } })
  local bar = F.object({
    DefaultColour = { R = 5, G = 6, B = 7, A = 255 },
    LightBarStates = map{ { { get = function() return 1 end }, { get = function() return { PresentationEffect = 0, BaseColour = { R = 0, G = 255, B = 0, A = 255 }, SecondaryColour = { R = 0, G = 0, B = 0, A = 255 }, ColorCycleDuration = 1.5 } end } } },
    DamageLightBarData = map{ { { get = function() return 3 end }, { get = function() return { R = 255, G = 0, B = 0, A = 255 } end } } },
  }, { path = "ArkansasLightBarData /Game/Data/LB.LB", cls = bar_cls })
  local ts_cls = F.class("Class /Script/ArkansasAdaptiveTriggers.AdaptiveTriggerSettings", { { "AdaptiveTriggerData", "SoftObjectProperty" } })
  local ls_cls = F.class("Class /Script/ArkansasLightBar.LightBarSettings", { { "LightBarDataAsset", "SoftObjectProperty" } })
  local trig_settings = F.object({ AdaptiveTriggerData = { ToString = function() return "/Game/Data/Profiles.Profiles" end, IsValid = function() return false end } }, { path = "x", cls = ts_cls })
  local lb_settings = F.object({ LightBarDataAsset = { ToString = function() return "/Game/Data/LB.LB" end, IsValid = function() return false end } }, { path = "y", cls = ls_cls })
  local loaded, loads = {}, {}
  local w = {}
  w.ue = {
    StaticFindObject = function(p)
      if p:find("Default__AdaptiveTriggerSettings", 1, true) then return trig_settings end
      if p:find("Default__LightBarSettings", 1, true) then return lb_settings end
    end,
    LoadAsset = function(p) loads[#loads + 1] = p; loaded[p] = true end,
    FindAllOf = function(c)
      if c == "AdaptiveTriggerDataAsset" and loaded["/Game/Data/Profiles.Profiles"] then return { counting(asset) } end
      if c == "ArkansasLightBarData" and loaded["/Game/Data/LB.LB"] then return { counting(bar) } end
      return {}
    end,
  }
  local g = make(w)
  local data, fresh = g.load_data()
  H.list_eq(loads, { "/Game/Data/Profiles.Profiles", "/Game/Data/LB.LB" }, "LoadAsset called with the soft paths from the settings default objects")
  H.eq(#fresh, 2, "both loaded")
  H.eq(data.triggers.common.SemiAutomatic.main.WeaponStartPos, 3, "numeric key 5 is SemiAutomatic; profile fields converted")
  H.eq(data.triggers.common.SemiAutomatic.main.Priority, 1, "Priority converted")
  H.eq(data.triggers.common.SemiAutomatic.alt.FeedbackPosition, 3, "alternative profile")
  H.truthy(data.triggers.custom["7:99"], "custom entry keyed by the FLocString")
  H.eq(data.lightbar.default[2], 6, "default colour"); H.eq(data.lightbar.states.MedKit.BaseColour.G, 255, "state 1 is MedKit"); H.eq(data.lightbar.damage[3][1], 255, "damage colour")
  local after_load = reads
  H.truthy(after_load > 0, "the assets were read during the load")
  for _ = 1, 5 do g.load_data(); g.group_weapon((g.controller())); g.group_lightbar((g.controller())) end
  H.eq(reads, after_load, "the asset objects are never touched again after the load")
  local convert_crumbs = 0
  for _, id in ipairs(crumb_ids()) do if id:find("data.triggers.convert", 1, true) then convert_crumbs = convert_crumbs + 1 end end
  H.eq(convert_crumbs, 1, "one conversion")
  -- a denied LoadAsset leaves the data unloaded and does not raise
  crumbs, files = {}, {}
  local g2 = make(w, "data.triggers.load\ndata.lightbar.load\n")
  loaded = {}
  local _, fresh2 = g2.load_data()
  H.eq(#fresh2, 0, "denied loads load nothing")
  -- retried only every 30 s, ten times at most
  local now, n = 0, 0
  local w3 = { ue = { StaticFindObject = w.ue.StaticFindObject, LoadAsset = function() n = n + 1 end, FindAllOf = function() return {} end } }
  crumbs, files = {}, {}
  local bc3 = bc_mod.new{ open = open, dir = "D/", log = L }; bc3:start()
  local g3 = game_mod.new{ ue = w3.ue, log = L, bc = bc3, clock = function() return now end }
  for i = 1, 30 do g3.load_data(); now = now + 31 end
  H.eq(n, 20, "ten attempts for each of the two assets, then it gives up")
  H.truthy(logged("giving up"), "and says so")
end

-- 7. no handle survives a poll: a new weapon is picked up from scratch -------------------------------------------------
do
  local w = world(); local g = make(w); with_data(g, { triggers = trig })
  local first = g.group_weapon((g.controller())).weapon.id
  w.equip = obj("PlayerEquipmentComponent /y", equip_cls, { EquippedWeapon = obj("Weapon_Other_C /y", weapon_cls, { Name = { StringTableID = 3, StringID = 3, StringTableName = "Items" }, PrimaryMode = obj("m", mode_cls("FireMode_HeavyWeapon_C"), { FireMode = 1 }) }) })
  w.pawn = obj("Pawn /y", pawn_cls, { EquipmentComponent = w.equip }); w.pc = obj("PC /y", pc_cls, { Pawn = w.pawn })
  local second = g.group_weapon((g.controller())).weapon.id
  H.truthy(first ~= second, "the new weapon is read on the next poll, not a cached one")
end

-- 7b. the load is logged whichever way it goes; a path that resolves is used even if the class search misses it
do
  local asset_cls = F.class("Class /Script/ArkansasAdaptiveTriggers.AdaptiveTriggerDataAsset", { { "CommonWeaponTriggerProfiles", "MapProperty" } })
  local asset = F.object({ CommonWeaponTriggerProfiles = { ForEach = function(self, cb) cb({ get = function() return 5 end }, { get = function() return { MainFireProfile = { ProfileType = 4 } } end }) end } },
    { path = "AdaptiveTriggerDataAsset /Game/Blueprints/Player/ForceFeedback/AdaptiveTriggers/AdaptiveTriggerProfiles.AdaptiveTriggerProfiles", cls = asset_cls })
  local ASSET = "/Game/Blueprints/Player/ForceFeedback/AdaptiveTriggers/AdaptiveTriggerProfiles.AdaptiveTriggerProfiles"
  local loaded = false
  local ue = {
    StaticFindObject = function(p) if p == ASSET and loaded then return asset end end,
    LoadAsset = function() loaded = true end,
    FindAllOf = function() return {} end,   -- the class search does not see it
  }
  local g = make({ ue = ue })
  local _, fresh = g.load_data()
  H.eq(fresh[1], "triggers", "loaded through the object the exact path returned")
  H.truthy(logged("sees 0 object(s)") and logged("StaticFindObject(path) found it"), "class count and path lookup logged after the load")
  H.truthy(logged("using the object StaticFindObject returned"), "and which object was used")
  -- nothing found at all: logged as such
  local g2 = make({ ue = { StaticFindObject = function() end, LoadAsset = function() end, FindAllOf = function() return {} end } })
  g2.load_data()
  H.truthy(logged("sees 0 object(s)") and logged("returned nothing"), "a load that did nothing is logged")
  -- weapon change: why no profiles
  local w = world(); local g3 = make(w); with_data(g3, { triggers = datatables.triggers{ common = {}, custom = {} } })
  g3.group_weapon((g3.controller()))
  H.truthy(logged("no profiles: custom table (0 entries) has no key 7:99") and logged("common table (0 entries) has no entry for mode SemiAutomatic"), "the log says exactly why nothing matched")
end

-- 8. the same access has the same step id in every group, so one crash denies it everywhere -------------------------------
do
  local w = world(); local g = make(w, "player.pawn\n"); with_data(g, { triggers = trig, lightbar = { states = { TacticleTimeDilation = {} }, damage = {} } })
  w.ttd = true
  H.eq(g.group_weapon((g.controller())).weapon, nil, "weapon group: no pawn read")
  H.eq(next(g.group_lightbar((g.controller())).bars), nil, "light bar group: no pawn read")
  H.eq(g.group_release((g.controller())).reloading, false, "release group: no pawn read, so it assumes nothing is happening")
end

-- 9. load attempts are capped per asset ----------------------------------------------------
do
  local now, loads = 0, 0
  local have_settings = false
  local ts_cls = F.class("Class /x", { { "AdaptiveTriggerData", "SoftObjectProperty" } })
  local settings = F.object({ AdaptiveTriggerData = { ToString = function() return "/Game/D/P.P" end, IsValid = function() return false end } }, { path = "s", cls = ts_cls })
  local ue = { StaticFindObject = function(p) if have_settings and p:find("AdaptiveTriggerSettings", 1, true) then return settings end end, LoadAsset = function() loads = loads + 1 end, FindAllOf = function() return {} end }
  crumbs, files = {}, {}
  local bc = bc_mod.new{ open = open, dir = "D/", log = L }; bc:start()
  local g = game_mod.new{ ue = ue, log = L, bc = bc, clock = function() return now end }
  for _ = 1, 25 do g.load_data(); now = now + 31 end
  have_settings = true
  g.load_data()
  -- With the known asset paths as a fallback there is always a path, so each asset is tried up to the attempt limit.
  H.eq(loads, 20, "two assets, ten load attempts each, then it gives up")
end

-- 10. the game's own controller toggles: read only, header members only, the default object skipped --------------------
do
  local gus_cls = F.class("Class /Script/Arkansas.IndianaGameUserSettings",
    { { "bControllerAdaptiveTriggersEnabled", "BoolProperty" }, { "bControllerLightBarEnabled", "BoolProperty" }, { "bControllerRumbleEnabled", "BoolProperty" } })
  local writes = 0
  local function gus(path, v)
    return F.object({ bControllerRumbleEnabled = v.rumble, bControllerAdaptiveTriggersEnabled = v.triggers, bControllerLightBarEnabled = v.lightbar },
      { path = path, cls = gus_cls, on_write = function() writes = writes + 1 end })
  end
  local cdo = gus("IndianaGameUserSettings /Script/Arkansas.Default__IndianaGameUserSettings", { rumble = true, triggers = true, lightbar = true })
  local live = gus("IndianaGameUserSettings /Engine/Transient.IndianaGameUserSettings_2147482548", { rumble = true, triggers = false, lightbar = false })
  local w = world()
  w.ue.FindAllOf = function(c) if c == "IndianaGameUserSettings" then return { cdo, live } end return {} end
  local g = make(w)
  local r = g.group_game_settings()
  H.eq(r.rumble, true, "rumble read from the live object"); H.eq(r.triggers, false, "adaptive triggers from the live object, not the default")
  H.eq(r.lightbar, false, "light bar")
  H.eq(writes, 0, "nothing is written")
  local seen = {}; for _, id in ipairs(crumb_ids()) do seen[id] = true end
  for _, id in ipairs{ "gamesettings.find", "gamesettings.name", "gamesettings.rumble", "gamesettings.triggers", "gamesettings.lightbar" } do
    H.truthy(seen[id], "breadcrumb before " .. id)
  end
  -- a class without the member reads nothing for it
  local bare = F.object({ bControllerRumbleEnabled = true }, { path = "IndianaGameUserSettings /Engine/Transient.X", cls = F.class("Class /Script/Arkansas.IndianaGameUserSettings", { { "bControllerRumbleEnabled", "BoolProperty" } }) })
  w.ue.FindAllOf = function(c) if c == "IndianaGameUserSettings" then return { bare } end return {} end
  r = make(w).group_game_settings()
  H.eq(r.rumble, true, "the reflected member is read"); H.eq(r.triggers, nil, "an unreflected member is not")
  -- only the default object: nothing
  w.ue.FindAllOf = function(c) if c == "IndianaGameUserSettings" then return { cdo } end return {} end
  H.eq(make(w).group_game_settings(), nil, "the default object alone is not read")
  -- a step denied after a crash is skipped, and the rest still runs
  w.ue.FindAllOf = function(c) if c == "IndianaGameUserSettings" then return { live } end return {} end
  r = make(w, "gamesettings.triggers\n").group_game_settings()
  H.eq(r.triggers, nil, "the denied step is skipped"); H.eq(r.rumble, true, "the others are read")
end

-- 5. trigger feel: the fire mode's timing, read only with the flag on --------------------------------------
do
  local wm = F.class("Class /Script/Arkansas.WeaponMode", {})
  local rm = F.class("Class /Script/Arkansas.RangedMode", {}, wm)
  local fm_cls = F.class("Class /Script/Arkansas.FireMode", { { "FireMode", "EnumProperty" }, { "ShotTime", "FloatProperty" },
    { "ShotsPerBurst", "ByteProperty" }, { "BurstDuration", "FloatProperty" }, { "ChargeDuration", "FloatProperty" } }, rm)
  local leaf = F.class("BlueprintGeneratedClass /Game/Blueprints/WEAP/WeaponModes/Variants/FireMode_LongGun.FireMode_LongGun_C", {}, fm_cls)
  local function feel_world(values)
    local w = world()
    w.weapon = obj("Weapon_AR_C /x", weapon_cls, { Name = { StringTableID = 1, StringID = 1, StringTableName = "Other" }, PrimaryMode = obj("m", leaf, values) })
    w.equip = obj("E /x", equip_cls, { EquippedWeapon = w.weapon }); w.pawn = obj("Pawn /x", pawn_cls, { EquipmentComponent = w.equip }); w.pc = obj("PC /x", pc_cls, { Pawn = w.pawn })
    return w
  end
  local function run(w, flag)
    crumbs, files, printed, accessed = {}, {}, {}, {}
    local bc = bc_mod.new{ open = open, dir = "D/", log = L }
    bc:start()
    local g = game_mod.new{ ue = w.ue, log = L, bc = bc, clock = function() return 0 end, trigger_feel = flag }
    with_data(g, { triggers = trig })
    return g.group_weapon((g.controller()))
  end
  local function touched(name) for _, k in ipairs(accessed) do if k == name then return true end end return false end

  local s = run(feel_world({ FireMode = 1, ShotTime = 0.1, ShotsPerBurst = 0, BurstDuration = 0, ChargeDuration = 0 }), false)
  H.eq(s.weapon.feel, nil, "flag off: no feel"); H.eq(touched("ShotTime"), false, "flag off: ShotTime never read")

  s = run(feel_world({ FireMode = 1, ShotTime = 0.1, ShotsPerBurst = 0, BurstDuration = 0, ChargeDuration = 0 }), true)
  H.eq(s.weapon.feel.mode, "automatic", "automatic"); H.eq(s.weapon.feel.interval, 100, "ShotTime read")
  local seen = {}; for _, id in ipairs(crumb_ids()) do seen[id] = true end
  for _, m in ipairs{ "ShotTime", "ShotsPerBurst", "BurstDuration", "ChargeDuration" } do H.truthy(seen["weapon.feel." .. m], "breadcrumb before " .. m) end

  s = run(feel_world({ FireMode = 2, ShotTime = 0.5, ShotsPerBurst = 3, BurstDuration = 0.24, ChargeDuration = 0 }), true)
  H.eq(s.weapon.feel.mode, "burst", "burst"); H.eq(s.weapon.feel.count, 3, "count"); H.eq(s.weapon.feel.interval, 80, "burst interval")
  s = run(feel_world({ FireMode = 3, ShotTime = 0.5, ChargeDuration = 1.2 }), true)
  H.eq(s.weapon.feel.charge, 1200, "charge time")

  -- a class that does not declare the members: nothing read, every value unknown
  local w = world(); w.weapon_name = nil
  s = run(w, true)
  H.eq(s.weapon.feel.mode, "semiautomatic", "mode still known"); H.eq(s.weapon.feel.interval, 0, "undeclared member: unknown")
  H.eq(touched("ShotTime"), false, "an undeclared member is never touched")

  -- melee: no fire mode members exist, none read
  local w3 = world(); w3.weapon = obj("Weapon_Blade_C /x", weapon_cls, { Name = { StringTableID = 2, StringID = 2, StringTableName = "Other" }, PrimaryMode = obj("m", melee_cls(), {}) })
  w3.equip = obj("E /x", equip_cls, { EquippedWeapon = w3.weapon }); w3.pawn = obj("Pawn /x", pawn_cls, { EquipmentComponent = w3.equip }); w3.pc = obj("PC /x", pc_cls, { Pawn = w3.pawn })
  s = run(w3, true)
  H.eq(s.weapon.feel.mode, "melee", "melee"); H.eq(touched("ShotTime"), false, "melee: nothing read")

  -- the per-weapon table: looked up by the weapon's name key, numbers added to the live timing
  local entry = { mode = "automatic", interval = 133, count = 0, charge = 0, amp = 5, freq = 38, kick_ms = 46, strength = 6, start = 4, ["end"] = 6 }
  local function run_table(w, weapons)
    crumbs, files, printed, accessed = {}, {}, {}, {}
    local g = game_mod.new{ ue = w.ue, log = L, clock = function() return 0 end, trigger_feel = true }
    with_data(g, { triggers = trig })
    g.inject_feel(weapons)
    return g, g.group_weapon((g.controller()))
  end
  local wt = feel_world({ FireMode = 1, ShotTime = 0.1, ShotsPerBurst = 0, BurstDuration = 0, ChargeDuration = 0 })
  local g
  g, s = run_table(wt, { ["1:1"] = entry })
  H.eq(s.weapon.feel.interval, 100, "table: the live interval stands"); H.eq(s.weapon.feel.strength, 6, "table: strength")
  H.eq(s.weapon.feel.amp, 5, "table: amp"); H.truthy(s.weapon.feel.tuned, "table: tuned")
  g, s = run_table(wt, { ["9:9"] = entry })
  H.eq(s.weapon.feel.tuned, nil, "table without this weapon: timing only")
  -- the default world's weapon has the game's own profile (custom 7:99): its break stands
  local wc = world()
  g, s = run_table(wc, { ["7:99"] = entry })
  H.eq(s.weapon.feel.strength, 0, "game profile: break kept"); H.eq(s.weapon.feel.amp, 5, "game profile: kick from the table")

  -- a beam weapon: one continuous buzz (an interval under 100 ms), only with beam_continuous
  do
    local wb = feel_world({ FireMode = 1, ShotTime = 0.16, ShotsPerBurst = 0, BurstDuration = 0, ChargeDuration = 0 })
    wb.weapon = obj("Weapon_SPCL_Spinbeam_Base_C /Game/Maps/L.L:PersistentLevel.Pawn.Weapon_SPCL_Spinbeam_Base_C_0", weapon_cls, { Name = { StringTableID = 1, StringID = 1, StringTableName = "Other" }, PrimaryMode = obj("m", leaf, { FireMode = 1, ShotTime = 0.16, ShotsPerBurst = 0, BurstDuration = 0, ChargeDuration = 0 }) })
    wb.equip = obj("E /x", equip_cls, { EquippedWeapon = wb.weapon }); wb.pawn = obj("Pawn /x", pawn_cls, { EquipmentComponent = wb.equip }); wb.pc = obj("PC /x", pc_cls, { Pawn = wb.pawn })
    for _, case in ipairs{ { true, 50 }, { false, 160 }, { nil, 160 } } do
      crumbs, files, printed, accessed = {}, {}, {}, {}
      local gb = game_mod.new{ ue = wb.ue, log = L, clock = function() return 0 end, trigger_feel = true, beam_continuous = case[1] }
      with_data(gb, { triggers = trig })
      H.eq(gb.group_weapon((gb.controller())).weapon.feel.interval, case[2], "beam_continuous " .. tostring(case[1]))
    end
  end

  -- one failed read of a member keeps the last value read for the same weapon (no flicker)
  local vals = { FireMode = 1, ShotTime = 0.1, ShotsPerBurst = 0, BurstDuration = 0, ChargeDuration = 0 }
  local wf = feel_world(vals)
  g, s = run_table(wf, {})
  H.eq(s.weapon.feel.interval, 100, "first read")
  vals.ShotTime = nil
  s = g.group_weapon((g.controller()))
  H.eq(s.weapon.feel.interval, 100, "a failed read keeps the last value")
  -- a different fire mode on the same weapon starts afresh
  vals.FireMode = 4
  s = g.group_weapon((g.controller()))
  H.eq(s.weapon.feel.interval, 0, "another fire mode does not inherit the last value")
end

-- 20. give: the one guarded call into the game's item library (T35) ----------------------------------------
do
  local ITEM = "/Game/Blueprints/WEAP/Class_MR/Tactical/Base/Weapon_MR_Tactical_BASE.Weapon_MR_Tactical_BASE_C"
  local SCRIPTS = "/Script/Arkansas.Default__Scripts"
  local scripts_cls = F.class("Class /Script/Arkansas.Scripts", {}, nil, { "GiveItemToPlayer", "GiveLootToPlayer" })
  local function give_world(o)
    o = o or {}
    local gw = { calls = {}, loads = 0, looked = {} }
    local cdo = F.object({ GiveItemToPlayer = function(self, cls, n) gw.calls[#gw.calls + 1] = { cls, n } end },
      { path = "Scripts " .. SCRIPTS, cls = o.cdo_cls or scripts_cls, invalid = o.cdo_invalid })
    local item = F.object({}, { path = "BlueprintGeneratedClass " .. ITEM, cls = F.class("Class /Script/CoreUObject.Class", {}) })
    gw.item, gw.cdo = item, cdo
    local loaded = o.preloaded ~= false
    gw.ue = {
      StaticFindObject = function(p)
        gw.looked[#gw.looked + 1] = p
        if p == SCRIPTS then if o.no_cdo then return nil end return o.cdo_placeholder and F.placeholder() or cdo end
        if p == ITEM and loaded then return o.item_placeholder and F.placeholder() or item end
      end,
    }
    if not o.no_load then gw.ue.LoadAsset = function(p) gw.loads = gw.loads + 1; if p == ITEM then loaded = true end end end
    return gw
  end
  local function ids_of(pred) local n = 0; for _, id in ipairs(crumb_ids()) do if pred(id) then n = n + 1 end end return n end
  local function first_index(id) for i, c in ipairs(crumb_ids()) do if c == id then return i end end end

  local gw = give_world()
  local g = make(gw)
  local ok, why = g.give(ITEM, 2)
  H.eq(ok, true, "give succeeds on a loaded class"); H.eq(#gw.calls, 1, "exactly one call"); H.eq(gw.calls[1][1], gw.item, "the class object is the argument"); H.eq(gw.calls[1][2], 2, "count passed")
  H.truthy(first_index("give.cdo") and first_index("give.class") and first_index("give.call"), "breadcrumbs for each give step")
  H.truthy(first_index("give.cdo") < first_index("give.call"), "the lookups are crumbed before the call")
  H.eq(gw.loads, 0, "a loaded class is not loaded again")

  -- the class is not loaded yet: load it, then look it up again
  gw = give_world{ preloaded = false }; g = make(gw)
  ok = g.give(ITEM, 1)
  H.eq(ok, true, "an unloaded class is loaded then given"); H.eq(gw.loads, 1, "LoadAsset called once"); H.truthy(first_index("give.load"), "the load has its own breadcrumb")
  gw = give_world{ preloaded = false, no_load = true }; g = make(gw)
  ok, why = g.give(ITEM, 1)
  H.eq(ok, false, "no LoadAsset and not loaded: refused"); H.truthy(why and why:find("not loaded", 1, true), "reason says not loaded"); H.eq(#gw.calls, 0, "no call")
  gw = give_world{ preloaded = false }; gw.ue.LoadAsset = function() gw.loads = gw.loads + 1 end; g = make(gw)
  ok, why = g.give(ITEM, 1)
  H.eq(ok, false, "a load that does not produce the class is refused"); H.eq(#gw.calls, 0, "no call after a failed load")

  -- refusals, each with no call
  local function refused(label, o, path, count, deny)
    local w2 = give_world(o); local g2 = make(w2, deny)
    local ok2, why2 = g2.give(path or ITEM, count or 1)
    H.eq(ok2, false, label); H.eq(#w2.calls, 0, label .. ": no call"); H.truthy(why2, label .. ": a reason")
  end
  refused("library object missing", { no_cdo = true })
  refused("library object is the placeholder", { cdo_placeholder = true })
  refused("library object invalid", { cdo_invalid = true })
  refused("function not in the reflected list", { cdo_cls = F.class("Class /Script/Arkansas.Scripts", {}, nil, { "GiveLootToPlayer" }) })
  refused("class is the placeholder", { item_placeholder = true })
  refused("count 0", nil, nil, 0)
  refused("count 100", nil, nil, 100)
  refused("fractional count", nil, nil, 1.5)
  refused("non-number count", nil, nil, "2")
  refused("path not a class path", nil, "/Game/Blueprints/Foo.Foo")
  refused("path is not a string", nil, 7)
  refused("denylisted step", nil, nil, nil, "give.call\n")
  w = give_world(); g = make(w, "give.cdo\n"); g.give(ITEM, 1)
  H.eq(#w.looked, 0, "a denylisted lookup step touches nothing")
  -- a bad argument is refused before any lookup
  w = give_world(); g = make(w); g.give(ITEM, 0)
  H.eq(#w.looked, 0, "bad count: nothing looked up")
  -- a Lua error inside the call is caught and reported
  w = give_world(); w.cdo.GiveItemToPlayer = nil
  local raiser = F.object({ GiveItemToPlayer = function() error("boom") end }, { path = "Scripts " .. SCRIPTS, cls = scripts_cls })
  w.ue.StaticFindObject = function(p) if p == SCRIPTS then return raiser end if p == ITEM then return w.item end end
  g = make(w); ok, why = g.give(ITEM, 1)
  H.eq(ok, false, "an error in the call is a refusal, not a raise")
end

-- 1e. the signal trace: every read through the one access point, change-only; observe still reads (T39) --------
do
  local trace = require("ow2ds.trace")
  local store = { text = "" }
  local tr = trace.new{ open = function() return { write = function(_, x) store.text = store.text .. x; return true end, close = function() end } end,
    path = "p", now = function() return 0 end, wall = function() return "w" end }
  local w = world()
  local g = make(w, nil, { signal = tr, lightbar_medkit = "observe", lightbar_poison = "observe" })
  local function has(s) return store.text:find(s, 1, true) ~= nil end
  g.group_pause((g.controller()), { cinematic = true })
  H.truthy(has("\tV\tpause.conv\tbIsInConversation\t-\tfalse\n"), "a bool read is traced by step id and member")
  H.truthy(has("\tV\tpause.cine\tbIsInCinematicMode\t-\tfalse\n"), "the cinematic flag too")
  H.truthy(has("\tV\tpause.fpvmesh\tFPVMesh\t-\t"), "an object read is traced")
  local n = #store.text
  g.group_pause((g.controller()), { cinematic = true })
  H.eq(#store.text, n, "the same values again: nothing written")
  w.conv = true; g.group_pause((g.controller()), { cinematic = true })
  H.truthy(has("\tV\tpause.conv\tbIsInConversation\tfalse\ttrue\n"), "a change: old and new")
  with_data(g, { lightbar = { states = { MedKit = { PresentationEffect = 2, ColorCycleDuration = 0.2 } }, damage = {} } })
  w.tox = 5; g.group_lightbar((g.controller()))
  H.truthy(has("\tV\tlightbar.toxicity\tGetCurrentToxicity\t-\t5\n"), "observe still makes the med kit read, and a number is traced")
  H.truthy(has("\tV\tlightbar.rad\tGetNormalizedRadToxicity\t"), "and the poisoning read")
  H.truthy(has("\tV\tplayer.equip\tEquipmentComponent\t-\tEquipmentComponent "), "an object by class and short name")
  -- rechamber = "observe" still follows the weapon's rechamber (its reads run)
  local w3 = world()
  local g3 = make(w3, nil, { signal = tr, rechamber = "observe" })
  g3.group_weapon((g3.controller()))
  H.truthy(has("\tV\tweapon.rechamber.req\tbRequiresReChamberOnFire\t"), "observe: the rechamber reads run")
  -- with the trace off, results are unchanged and nothing is written
  local g2 = make(world(), nil, {})
  H.eq(g2.group_pause((g2.controller()), { cinematic = true }).paused, false, "no trace: same result")
end

-- the trace's spelling of values
do
  local t = game_mod.trace_text
  H.eq(t(true), "true", "bool"); H.eq(t(3), "3", "integer"); H.eq(t(0.25), "0.25", "float")
  H.eq(t(nil, "absent"), "nil (absent)", "a failed read says why"); H.eq(t(nil), "nil", "plain nil")
  H.eq(t({ "A", "B" }), "[A,B]", "a list"); H.eq(t({ StringID = 2, StringTableID = 1 }), "{StringID=2,StringTableID=1}", "a struct's fields, sorted")
  H.eq(#t({ string.rep("x", 900) }), 600, "long text is cut")
  H.eq(#t(string.rep("y", 900)), 600, "a long string too")
  H.eq(t(0.123456789), "0.123456789", "small changes survive")
  H.eq(t({ F.object({}, { path = "A /a", cls = F.class("Class /S.A", {}) }), F.object({}, { path = "B /b", cls = F.class("Class /S.B", {}) }) }), "[2 objects]", "a list of objects is counted, not named")
  H.eq(t(F.object({}, { path = "Gone /g", invalid = true, cls = F.class("Class /S.G", {}) })), "object (not valid)", "an invalid object is not named")
  local o = F.object({}, { path = "MedKitComponent /Game/X.Y:MedKit_1", cls = F.class("Class /Script/Arkansas.MedKitComponent", {}) })
  H.truthy(t(o):find("^MedKitComponent "), "an object: class first")
end
H.done("game")
