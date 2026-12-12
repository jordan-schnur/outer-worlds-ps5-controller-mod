package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local log = require("ow2ds.log")
local game_mod = require("ow2ds.game")

local writes = 0 -- any assignment to a fake game object lands here

-- A fake UObject. `data` holds real properties; reads of anything else return the
-- placeholder this UE4SS build returns for missing properties.
local placeholder_mt = { __tostring = function() return "TrivialObject: 0000026610D9E9A8" end }
local function placeholder() return setmetatable({ IsValid = function() return true end }, placeholder_mt) end

local function fake_class(name, keys, super)
  return {
    GetFullName = function() return "Class /Script/Fake." .. name end,
    GetFName = function() return { ToString = function() return name end } end,
    ForEachProperty = function(self, cb)
      for _, k in ipairs(keys) do
        if cb({ GetFName = function() return { ToString = function() return k end } end, GetFullName = function() return "Property " .. k end }) then return end
      end
    end,
    ForEachFunction = function() end,
    GetSuperStruct = function() return super end,
    IsValid = function() return true end,
  }
end

local function fake_obj(class_name, data, opts)
  opts = opts or {}
  local keys = {}
  for k in pairs(data) do keys[#keys + 1] = k end
  table.sort(keys)
  local cls = fake_class(class_name, keys)
  local o = setmetatable({}, {
    __index = function(_, k)
      if k == "IsValid" then return function() return true end end
      if k == "GetClass" then return function() return opts.no_reflection and nil or cls end end
      if k == "GetFullName" then return function() return class_name .. " " .. (opts.path or ("/Game/Fake." .. class_name)) end end
      if data[k] ~= nil then return data[k] end
      return placeholder()
    end,
    __newindex = function() writes = writes + 1 end,
  })
  return o
end

local function layers(ue, clock)
  local out = {}
  local L = log.new{ print = function(m) out[#out + 1] = m end, level = "debug" }
  return game_mod.new{ ue = ue, log = L, clock = clock or function() return 0 end }, L, out
end

-- is_real: nil, the placeholder and invalid objects are absent
H.eq(game_mod.is_real(nil), false, "nil")
H.eq(game_mod.is_real(0), true, "zero is real")
H.eq(game_mod.is_real(false), true, "false is real")
H.eq(game_mod.is_real("x"), true, "string")
H.eq(game_mod.is_real(placeholder()), false, "placeholder")
H.eq(game_mod.is_real(setmetatable({}, placeholder_mt)), false, "placeholder without IsValid")
H.eq(game_mod.is_real({ IsValid = function() return false end }), false, "invalid object")
H.eq(game_mod.is_real({ IsValid = function() return true end }), true, "valid object")
H.eq(game_mod.is_real({}), true, "plain table without IsValid")

-- prop(): a missing property is absent whether or not the class can be reflected
local g = layers({})
local real = fake_obj("Thing", { Health = 50, bFlag = false })
H.eq(g.prop(real, "Health"), 50, "real property")
H.eq(g.prop(real, "bFlag"), false, "false property is kept")
H.eq(g.prop(real, "Nope"), nil, "missing property is absent, not the placeholder")
local blind = fake_obj("Thing", { Health = 50 }, { no_reflection = true })
H.eq(g.prop(blind, "Health"), 50, "unreflectable class: real value")
H.eq(g.prop(blind, "Nope"), nil, "unreflectable class: placeholder is still absent")
H.eq(g.prop(nil, "x"), nil, "nil object")
local mixed = fake_obj("Thing", {})
H.eq(select("#", g.prop(mixed, "A")), 1, "one return value")

-- supers: a property inherited from a super class counts
local sup_cls = fake_class("Base", { "Inherited" })
local child_cls = fake_class("Child", { "Own" }, sup_cls)
local child = setmetatable({}, { __index = function(_, k)
  if k == "GetClass" then return function() return child_cls end end
  if k == "Inherited" then return 7 end
  if k == "Own" then return 8 end
  return placeholder()
end })
H.eq(g.prop(child, "Inherited"), 7, "inherited property")
H.eq(g.prop(child, "Own"), 8, "own property")
H.eq(g.prop(child, "Other"), nil, "not on either class")

-- the weapon guesses no longer match placeholders
local pawn = fake_obj("Pawn", { Health = 10 })
local pc = fake_obj("PlayerController", { Pawn = pawn })
local gw = layers({ FindFirstOf = function(c) if c == "PlayerController" then return pc end end })
local snap = gw.snapshot{ triggers = true, lightbar = true, colour = "auto" }
H.eq(snap.weapon, nil, "placeholder is not mistaken for a weapon")
H.eq(snap.health, nil, "no max health: no fraction")

-- keep_invalid: an unloaded reference reports invalid but still has a path
local invalid_ref = setmetatable({}, { __index = function(_, k)
  if k == "IsValid" then return function() return false end end
  if k == "ToString" then return function() return "/Game/Data/Unloaded.Unloaded" end end
  return placeholder()
end })
H.eq(game_mod.is_real(invalid_ref), false, "invalid object is absent by default")
H.eq(game_mod.is_real(invalid_ref, true), true, "invalid object kept when asked")
H.eq(game_mod.is_real(placeholder(), true), false, "placeholder never kept")
do
  local holder = fake_obj("Settings", { Soft = invalid_ref })
  local gk = layers({})
  H.eq(gk.prop(holder, "Soft"), nil, "default read drops the invalid reference")
  H.eq((gk.soft_path(gk.prop(holder, "Soft", true))), "/Game/Data/Unloaded.Unloaded", "keep_invalid read reaches the path")
end

-- soft path readings
local gs = layers({})
H.eq((gs.soft_path("/Game/A/B.B")), "/Game/A/B.B", "string path")
H.eq((gs.soft_path({ ToString = function() return "/Game/C/D.D" end })), "/Game/C/D.D", "ToString")
H.eq((gs.soft_path(placeholder())), nil, "placeholder has no path")
H.eq((gs.soft_path({ get = function() return { GetFullName = function() return "DataAsset /Game/E/F.F" end } end })), "/Game/E/F.F", "full name reduced to the path")
H.eq((gs.soft_path(nil)), nil, "nil")

-- asset loading: path from the settings default object, LoadAsset, then found; retried at most every 30 s
do
  local now, loads, loaded = 0, {}, false
  local settings = fake_obj("AdaptiveTriggerSettings", { AdaptiveTriggerData = "/Game/Data/AdaptiveTriggerProfiles.AdaptiveTriggerProfiles" })
  local map = setmetatable({}, { __len = function() return 3 end })
  local asset = fake_obj("AdaptiveTriggerDataAsset", { CommonWeaponTriggerProfiles = map, CustomWeaponTriggerProfiles = map })
  local ue = {
    StaticFindObject = function(p) if p:find("Default__AdaptiveTriggerSettings", 1, true) then return settings end end,
    LoadAsset = function(p) loads[#loads + 1] = p; loaded = true end,
    FindAllOf = function(c) if c == "AdaptiveTriggerDataAsset" and loaded then return { asset } end return {} end,
    FindFirstOf = function() end,
  }
  local ga, _, out = layers(ue, function() return now end)
  ga.ensure_assets()
  H.eq(loads[1], "/Game/Data/AdaptiveTriggerProfiles.AdaptiveTriggerProfiles", "LoadAsset called with the soft path")
  H.eq(ga.assets().triggers, asset, "trigger asset cached")
  local logged = false
  for _, m in ipairs(out) do if m:find("trigger asset loaded", 1, true) and m:find("CommonWeaponTriggerProfiles=3", 1, true) then logged = true end end
  H.truthy(logged, "map sizes logged")
  ga.ensure_assets(); now = 100; ga.ensure_assets()
  H.eq(#loads, 1, "no reload once cached")

  -- failure: retries only every 30 s
  loads, loaded, now = {}, false, 0
  ue.LoadAsset = function(p) loads[#loads + 1] = p end
  local gb = layers(ue, function() return now end)
  gb.ensure_assets(); now = 10; gb.ensure_assets(); now = 29; gb.ensure_assets()
  H.eq(#loads, 1, "failed load is not retried inside 30 s")
  now = 31; gb.ensure_assets()
  H.eq(#loads, 2, "retried after 30 s")
  H.eq(gb.assets().triggers, nil, "still not loaded")

  -- an unloaded soft reference (reports invalid) still loads
  local settings2 = fake_obj("AdaptiveTriggerSettings", { AdaptiveTriggerData = setmetatable({}, { __index = function(_, k)
    if k == "IsValid" then return function() return false end end
    if k == "ToString" then return function() return "/Game/Data/Soft.Soft" end end
    return placeholder()
  end }) })
  local loads2, loaded2 = {}, false
  local ue2 = {
    StaticFindObject = function(p) if p:find("Default__AdaptiveTriggerSettings", 1, true) then return settings2 end end,
    LoadAsset = function(p) loads2[#loads2 + 1] = p; loaded2 = true end,
    FindAllOf = function(c) if c == "AdaptiveTriggerDataAsset" and loaded2 then return { asset } end return {} end,
  }
  layers(ue2).ensure_assets()
  H.eq(loads2[1], "/Game/Data/Soft.Soft", "invalid-looking soft reference is still loaded")

  -- gives up after ten attempts
  local n3, t3 = 0, 0
  local ue3 = { StaticFindObject = ue.StaticFindObject, LoadAsset = function() n3 = n3 + 1 end, FindAllOf = function() return {} end }
  local g3 = layers(ue3, function() return t3 end)
  for i = 1, 30 do g3.ensure_assets(); t3 = t3 + 31 end
  H.eq(n3, 10, "stops retrying after ten attempts")

  -- LoadAsset missing or raising: no raise
  ue.LoadAsset = function() error("boom") end
  local gc = layers(ue, function() return 0 end)
  H.truthy(pcall(gc.ensure_assets), "raising LoadAsset")
  ue.LoadAsset = nil
  H.truthy(pcall(layers(ue).ensure_assets), "missing LoadAsset")
end

-- light bar asset reference on the subsystem default object
do
  local bar = fake_obj("ArkansasLightBarData", { LightBarStates = setmetatable({}, { __len = function() return 6 end }), DamageLightBarData = setmetatable({}, { __len = function() return 1 end }) })
  local cdo = fake_obj("ArkansasLightBarSubsystem", { LightBarDataAsset = bar })
  local gl = layers({ StaticFindObject = function(p) if p:find("Default__ArkansasLightBarSubsystem", 1, true) then return cdo end end, FindAllOf = function() return {} end })
  gl.ensure_assets()
  H.eq(gl.assets().lightbar, bar, "light bar asset taken from the subsystem default object")
  local gn = layers({ StaticFindObject = function() return fake_obj("ArkansasLightBarSubsystem", {}) end, FindAllOf = function() return {} end })
  gn.ensure_assets()
  H.eq(gn.assets().lightbar, nil, "no reference: stays unloaded")
  -- a soft reference on the subsystem default object is loaded by path
  local lb_loaded, lb_loads = false, {}
  local cdo2 = fake_obj("ArkansasLightBarSubsystem", { LightBarDataAsset = setmetatable({}, { __index = function(_, k)
    if k == "IsValid" then return function() return false end end
    if k == "ToString" then return function() return "/Game/Data/ArkansasLightBar_DA.ArkansasLightBar_DA" end end
    return placeholder()
  end }) })
  local gs2 = layers({ StaticFindObject = function() return cdo2 end, LoadAsset = function(p) lb_loads[#lb_loads + 1] = p; lb_loaded = true end,
    FindAllOf = function(c) if c == "ArkansasLightBarData" and lb_loaded then return { bar } end return {} end })
  gs2.ensure_assets()
  H.eq(lb_loads[1], "/Game/Data/ArkansasLightBar_DA.ArkansasLightBar_DA", "light bar soft path loaded")
  H.eq(gs2.assets().lightbar, bar, "light bar asset cached after loading")
end

-- the probe: safe with nothing, raises never, writes numbered files, writes nothing to the game
local function run_probe(ue, existing)
  local game, L = layers(ue)
  local files, order = {}, {}
  local open = function(path, mode)
    if mode == "r" then
      if existing[path] then return { close = function() end } end
      return nil
    end
    local f = { buf = {} }
    files[path] = f
    order[#order + 1] = path
    function f:write(s) f.buf[#f.buf + 1] = s; return f end
    function f:close() end
    return f
  end
  local glyphs = require("ow2ds.glyphs").new{ game = game, log = L, ue = ue, open = open }
  local probe = require("ow2ds.probe").new{ game = game, log = L, ue = ue, open = open, glyphs = glyphs }
  local path = probe.run("r/ow2ds_probe.txt", "test")
  return path, files, probe
end

for label, ue in pairs{
  empty = {},
  nils = { FindFirstOf = function() end, FindAllOf = function() end, StaticFindObject = function() end, ForEachUObject = function() end },
  raising = { FindFirstOf = function() error("x") end, FindAllOf = function() error("x") end, StaticFindObject = function() error("x") end, ForEachUObject = function() error("x") end, LoadAsset = function() error("x") end },
} do
  local path, files = run_probe(ue, {})
  H.eq(path, "r/ow2ds_probe.txt", "probe writes: " .. label)
  local text = table.concat(files[path].buf)
  H.truthy(text:find("OW2DualSense probe report v2", 1, true), "header: " .. label)
  H.truthy(text:find("not found", 1, true), "records misses: " .. label)
  H.truthy(text:find("no player controller", 1, true), "records no controller: " .. label)
end

do
  local path = run_probe({}, { ["r/ow2ds_probe.txt"] = true, ["r/ow2ds_probe_2.txt"] = true })
  H.eq(path, "r/ow2ds_probe_3.txt", "numbered beside the first, never overwriting")
end

do
  -- a populated fake world
  writes = 0
  local enum = { ForEachName = function(self, cb) cb({ ToString = function() return "Feedback" end }, 1); cb({ ToString = function() return "Weapon" end }, 2) end, IsValid = function() return true end, GetFullName = function() return "Enum /Script/D11AdaptiveTriggers.EAdaptiveTriggerProfileType" end }
  local ref_target = fake_obj("OwWeaponData", { Damage = 9 }, { path = "/Game/Data/RifleData.RifleData" })
  local map = {
    ForEach = function(self, cb) cb("Rifle", { get = function() return 11 end }); cb("Pistol", { get = function() return 22 end }); cb("Data", ref_target) end,
    Contains = function() return true end,
  }
  setmetatable(map, { __len = function() return 2 end })
  local asset = fake_obj("AdaptiveTriggerDataAsset", { CommonWeaponTriggerProfiles = map })
  local weapon = fake_obj("RifleWeapon_C", { AmmoCount = 12, Mesh = 1 }, { path = "/Game/Maps/L.L:PersistentLevel.Pawn_1.RifleWeapon_C_1" })
  local pawn = fake_obj("OwPawn_C", { Health = 80, CurrentWeapon = weapon, Mesh = 2, bIsDead = false }, { path = "/Game/Maps/L.L:PersistentLevel.Pawn_1" })
  local pc = fake_obj("OwPlayerController_C", { Pawn = pawn, Unrelated = 3 })
  local setting = fake_obj("OEIFloatSetting", { Value = 0.5 }, { path = "/Game/UI/Menus/SettingsMenu/GamepadSensitivity.GamepadSensitivity" })
  local other = fake_obj("OEIBooleanSetting", { Value = true }, { path = "/Game/UI/Menus/Difficulty/Limited.Limited" })
  local icons = fake_obj("SonyControllerIconsAsset", { Glyph = 1 }, { path = "/Game/UI/SonyControllerIcons.SonyControllerIcons" })
  local everything = { pc, pawn, weapon, setting, other, icons, asset }
  local ue = {
    FindFirstOf = function(c) if c == "PlayerController" then return pc end end,
    FindAllOf = function(c) if c == "AdaptiveTriggerDataAsset" then return { asset } end return {} end,
    StaticFindObject = function(p) if p:find("EAdaptiveTriggerProfileType", 1, true) then return enum end end,
    ForEachUObject = function(cb) for i, o in ipairs(everything) do cb(o, 0, i) end end,
  }
  local path, files = run_probe(ue, {})
  local text = table.concat(files[path].buf)
  H.truthy(text:find("Feedback = 1", 1, true) and text:find("Weapon = 2", 1, true), "enum names and values")
  H.truthy(text:find('["Rifle"] = 11', 1, true) and text:find('["Pistol"] = 22', 1, true), "every map key and value of a data asset")
  H.truthy(text:find('["Data"] = object OwWeaponData /Game/Data/RifleData.RifleData', 1, true), "an object value in a map is an object, not a container")
  H.truthy(text:find("Health = 80", 1, true), "pawn property matching a keyword")
  H.truthy(text:find("bIsDead = false", 1, true), "false value kept")
  H.eq(text:find("Unrelated", 1, true), nil, "non-matching controller property omitted")
  H.truthy(text:find("AmmoCount = 12", 1, true), "weapon owned by the pawn")
  H.truthy(text:find("OEIFloatSetting: 1", 1, true) and text:find("OEIBooleanSetting: 1", 1, true), "OEI class counts")
  H.truthy(text:find("GamepadSensitivity", 1, true), "input-related setting listed")
  H.truthy(text:find("Value = 0.5", 1, true), "its properties dumped")
  H.truthy(text:find("SonyControllerIcons", 1, true), "glyph asset object listed")
  H.eq(text:find("TrivialObject", 1, true), nil, "the placeholder never reaches the report")
  H.eq(writes, 0, "the probe writes nothing to the game")
end

H.done("ue_layers")
