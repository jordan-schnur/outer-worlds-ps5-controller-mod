package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local F = require("fakes")
local log = require("ow2ds.log")
local bc_mod = require("ow2ds.breadcrumb")
local game_mod = require("ow2ds.game")
local mr = require("ow2ds.menu_rows")

-- 1. the row table: every row names a tag of our own, a live DLL setting and a type ------------------
do
  local tags, ids = {}, {}
  for _, r in ipairs(mr.ROWS) do
    H.truthy(r.tag:find("^OEIUserSetting%.DualSense%.%a+$"), "tag in our own branch: " .. r.tag)
    H.truthy(r.id:find("^%l+%.[%l_]+$"), "DLL id: " .. r.id)
    H.truthy(r.kind == "bool" or r.kind == "float", "kind: " .. r.id)
    if r.kind == "float" then H.truthy(r.min < r.max and r.default >= r.min and r.default <= r.max, "range: " .. r.id) end
    H.eq(tags[r.tag], nil, "tag once: " .. r.tag); tags[r.tag] = true
    H.eq(ids[r.id], nil, "id once: " .. r.id); ids[r.id] = true
  end
  H.truthy(#mr.ROWS >= 5, "the rows the IC listed: strength, haptics, brightness and the toggles")
end

-- 2. a value becomes one set line, or nothing ------------------------------------------------------
do
  local function row(id) for _, r in ipairs(mr.ROWS) do if r.id == id then return r end end end
  H.eq(mr.line(row("triggers.enabled"), true), "set triggers.enabled yes", "bool on")
  H.eq(mr.line(row("triggers.enabled"), false), "set triggers.enabled no", "bool off")
  H.eq(mr.line(row("triggers.enabled"), 1), nil, "a bool row takes only a boolean")
  H.eq(mr.line(row("triggers.strength_scale"), 0.5), "set triggers.strength_scale 0.5", "float")
  H.eq(mr.line(row("triggers.strength_scale"), 0.123456), "set triggers.strength_scale 0.12", "two decimals, as the menu steps")
  H.eq(mr.line(row("triggers.strength_scale"), 1), "set triggers.strength_scale 1", "no trailing zeros")
  H.eq(mr.line(row("triggers.strength_scale"), 7), "set triggers.strength_scale 1", "clamped to the DLL's range")
  H.eq(mr.line(row("triggers.strength_scale"), -1), "set triggers.strength_scale 0", "clamped below")
  H.eq(mr.line(row("triggers.strength_scale"), 0 / 0), nil, "NaN sends nothing")
  H.eq(mr.line(row("triggers.strength_scale"), "0.5"), nil, "a float row takes only a number")
  H.eq(mr.line(row("haptics.gain"), 2.5), "set haptics.gain 2.5", "haptics gain keeps its own range")
end

-- 3. the sync rule: these rows exist only with our pak, so a value read is the player's own choice ----
do
  local T = {}
  for _, r in ipairs(mr.ROWS) do T[r.id] = r.tag end
  local m = mr.new()
  local out = m:observe{ [T["triggers.enabled"]] = true, [T["triggers.strength_scale"]] = 0.5 }
  H.list_eq(out, { "set triggers.enabled yes", "set triggers.strength_scale 0.5" }, "the first reading is sent, in row order")
  H.all_valid(out, "menu row")
  H.eq(#m:observe{ [T["triggers.enabled"]] = true, [T["triggers.strength_scale"]] = 0.5 }, 0, "unchanged sends nothing")
  H.eq(#m:observe{ [T["triggers.strength_scale"]] = 0.501 }, 0, "a change below the menu's step sends nothing")
  H.list_eq(m:observe{ [T["triggers.enabled"]] = false }, { "set triggers.enabled no" }, "a change is sent")
  H.eq(#m:observe{ ["OEIUserSetting.Controls.MouseSmoothing"] = true }, 0, "the game's own tags are ignored")
  H.eq(#m:observe{}, 0, "no rows (pak not installed) sends nothing")
  H.list_eq(m:replay(), { "set triggers.enabled no", "set triggers.strength_scale 0.5" }, "replay after the DLL reconnects")
  H.eq(#mr.new():replay(), 0, "nothing read, nothing replayed")
end

-- 4. the reader: the live settings subsystem's value maps, read only ---------------------------------
local printed = {}
local L = log.new{ print = function(m) printed[#printed + 1] = m end, level = "debug" }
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
local function make(ue, deny)
  crumbs, files = {}, {}
  if deny then files["D/ow2ds_denylist.txt"] = deny end
  local bc = bc_mod.new{ open = open, dir = "D/", log = L }
  bc:start()
  return game_mod.new{ ue = ue, log = L, bc = bc }
end

-- A fake TMap: ForEach(key, value) with UE4SS-style wrapped values (:get()).
local function tmap(entries)
  return { ForEach = function(_, cb)
    for _, e in ipairs(entries) do
      local k = { get = function() return { TagName = { ToString = function() return e[1] end } } end }
      local v = { get = function() return e[2] end }
      if cb(k, v) then return end
    end
  end }
end

do
  local cls = F.class("BlueprintGeneratedClass /Game/UI/Menus/SettingsMenu/Subsystem/SettingsSubsystem.SettingsSubsystem_C", {},
    F.class("Class /Script/Arkansas.OwSettingsSubsystem", {},
      F.class("Class /Script/OEISettings.OEISettingsSubsystem", { { "RuntimeBoolSettings", "MapProperty" }, { "RuntimeFloatSettings", "MapProperty" } })))
  local writes = 0
  local function sub(path, bools, floats)
    return F.object({ RuntimeBoolSettings = tmap(bools), RuntimeFloatSettings = tmap(floats) },
      { path = path, cls = cls, on_write = function() writes = writes + 1 end })
  end
  local cdo = sub("SettingsSubsystem_C /Game/UI/Menus/SettingsMenu/Subsystem/SettingsSubsystem.Default__SettingsSubsystem_C",
    { { "OEIUserSetting.DualSense.TriggersEnabled", { bValue = false } } }, {})
  local live = sub("SettingsSubsystem_C /Engine/Transient.GameEngine_1:BP_GameInstance_C_1.SettingsSubsystem_C_2147482472",
    { { "OEIUserSetting.Controls.MouseSmoothing", { bValue = true } }, { "OEIUserSetting.DualSense.TriggersEnabled", { bValue = true } } },
    { { "OEIUserSetting.DualSense.TriggerStrength", { Value = 0.75 } }, { "OEIUserSetting.Controls.LookPitchMultiplier", { Value = 0.5625 } } })
  local ue = { FindAllOf = function(c) if c == "OwSettingsSubsystem" then return { cdo, live } end return {} end }
  local r = make(ue).group_menu_rows()
  H.eq(r["OEIUserSetting.DualSense.TriggersEnabled"], true, "a bool row from the live subsystem, not the default object")
  H.eq(r["OEIUserSetting.DualSense.TriggerStrength"], 0.75, "a float row")
  H.eq(r["OEIUserSetting.Controls.MouseSmoothing"], nil, "the game's own rows are not collected")
  H.eq(writes, 0, "nothing is written")
  local seen = {}; for _, c in ipairs(crumbs) do seen[(c:match("^([^|]*)"))] = true end
  for _, id in ipairs{ "menurows.find", "menurows.name", "menurows.bools", "menurows.floats" } do H.truthy(seen[id], "breadcrumb before " .. id) end
  -- all = true (the probe) collects the game's own tags too, to show the maps can be read at all
  r = make(ue).group_menu_rows(true)
  H.eq(r["OEIUserSetting.Controls.MouseSmoothing"], true, "all: the game's bool rows")
  H.eq(r["OEIUserSetting.Controls.LookPitchMultiplier"], 0.5625, "all: the game's float rows")
  -- a step denied after a crash is skipped; the other map is still read
  r = make(ue, "menurows.bools\n").group_menu_rows()
  H.eq(r["OEIUserSetting.DualSense.TriggersEnabled"], nil, "denied map skipped"); H.eq(r["OEIUserSetting.DualSense.TriggerStrength"], 0.75, "the other map read")
  -- only the default object: nothing
  H.eq(make{ FindAllOf = function() return { cdo } end }.group_menu_rows(), nil, "the default object alone is not read")
  -- a class without the maps reads nothing
  local bare = F.object({}, { path = "X /Engine/Transient.Y", cls = F.class("Class /Script/Arkansas.OwSettingsSubsystem", {}) })
  r = make{ FindAllOf = function() return { bare } end }.group_menu_rows()
  H.eq(next(r), nil, "unreflected maps are not read")
end

H.done("test_menu_rows")
