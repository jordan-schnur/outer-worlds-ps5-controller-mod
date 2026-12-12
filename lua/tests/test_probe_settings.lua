package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local F = require("fakes")
local log = require("ow2ds.log")
local game_mod = require("ow2ds.game")
local probe_mod = require("ow2ds.probe")
local names = require("ow2ds.names")

local L = log.new{ print = function() end, level = "off" }

-- UE4SS arrays: ForEach(index, element) with :get() on each element.
local function arr(items)
  return { ForEach = function(self, cb)
    for i, v in ipairs(items) do if cb(i, { get = function() return v end }) then return end end
  end, GetArrayNum = function() return #items end }
end
local function item(setting, stype, asset) return { SettingToBuild = { SettingType = stype or 0, UserSettingToBuild = setting, SettingAssetToBuild = asset } } end

local writes = 0
local function on_write() writes = writes + 1 end
local list_cls = F.class("Class /Script/Arkansas.OwSettingsList", { { "CombinedSettingsList", "ArrayProperty" } })
local function settings_list(path, controller_items)
  return F.object({ CombinedSettingsList = arr{
    { SettingCategory = 3, SubcategoryGroups = arr{
      { bUseSubcategoryEnum = true, SubcategoryEnum = 4, SettingItemsInGroup = arr(controller_items) } } } } },
    { path = path, cls = list_cls, on_write = on_write })
end
local full = settings_list("OwSettingsList " .. names.settings_list, { item(186), item(110), item(209), item(210) })
-- the open menu's own copy drops the two PS5 rows
local runtime = settings_list("OwSettingsList /Engine/Transient.Runtime", { item(186), item(110) })

local sub_cls = F.class("BlueprintGeneratedClass /Game/SettingsSubsystem.SettingsSubsystem_C", {},
  F.class("Class /Script/Arkansas.OwSettingsSubsystem", { { "HiddenTags", "ArrayProperty" }, { "CombinedSettingsList", "ObjectProperty" },
    { "RuntimeBoolSettings", "MapProperty" }, { "RuntimeFloatSettings", "MapProperty" } }))
-- UE4SS maps: ForEach(key, value) with :get() on both.
local function tmap(entries)
  return { ForEach = function(_, cb)
    for _, e in ipairs(entries) do
      if cb({ get = function() return { TagName = e[1] } end }, { get = function() return e[2] end }) then return end
    end
  end }
end
local subsystem = F.object({ HiddenTags = arr{ { TagName = "OEIUserSetting.Gameplay.UseXboxSaves" } }, CombinedSettingsList = full,
    RuntimeBoolSettings = tmap{ { "OEIUserSetting.Controls.MouseSmoothing", { bValue = true } } },
    RuntimeFloatSettings = tmap{ { "OEIUserSetting.Controls.LookPitchMultiplier", { Value = 0.5625 } } } },
  { path = "SettingsSubsystem_C /Engine/Transient.GameEngine_1:SettingsSubsystem_C_1", cls = sub_cls, on_write = on_write })
local widget_cls = F.class("WidgetBlueprintGeneratedClass /Game/UI/Menus/SettingsMenu/SettingsMenu_BP.SettingsMenu_BP_C", {},
  F.class("Class /Script/Arkansas.SettingsMenuWidget", { { "UserSettings", "ArrayProperty" }, { "DisplayUserSettings", "ArrayProperty" }, { "RuntimeCombinedSettingsList", "ObjectProperty" } }))
local widget = F.object({ UserSettings = arr{ 1, 2, 3 }, DisplayUserSettings = arr{ 1, 2 }, RuntimeCombinedSettingsList = runtime },
  { path = "SettingsMenu_BP_C /Engine/Transient.Menu", cls = widget_cls, on_write = on_write })

local menu_open = true
local ue = {
  FindFirstOf = function() return nil end,
  FindAllOf = function(c)
    if c == "SettingsSubsystem_C" then return { subsystem } end
    if c == "SettingsMenu_BP_C" and menu_open then return { widget } end
    return {}
  end,
  StaticFindObject = function(p) if p == names.settings_list then return full end end,
}

local files = {}
local function open(path, mode)
  if mode == "r" then return nil end
  files[path] = ""
  return { write = function(_, s) files[path] = files[path] .. s end, close = function() end }
end
local g = game_mod.new{ ue = ue, log = L, clock = function() return 0 end }
local p = probe_mod.new{ game = g, log = L, ue = ue, clock = function() return 0 end, open = open }
local path = p.run("R/probe.txt", "test")
H.truthy(path, "a report is written")
local text = files[path] or ""
local function has(s, label) H.truthy(text:find(s, 1, true), label or s) end
has("== settings menu (read only)")
has("ESetting 209 <- EnableAdaptiveTriggers", "the asset's rows are listed with the watched ones marked")
has("group: subcategory 4", "the controller group is shown")
has("hidden tag OEIUserSetting.Gameplay.UseXboxSaves", "hidden tags are listed")
has("widget SettingsMenu_BP_C", "the open menu widget is found")
has("DisplayUserSettings: 2", "the built row count is shown")
-- the full list says listed, the widget's copy says not listed
local first = text:find("EnableAdaptiveTriggers (209): listed", 1, true)
local second = text:find("EnableAdaptiveTriggers (209): NOT listed", 1, true)
H.truthy(first and second and second > first, "the runtime list's missing rows are called out")
has("OEI setting values: 2 readable", "the OEI value maps are read, read only")
has("OEIUserSetting.Controls.LookPitchMultiplier = 0.5625", "a sample value is shown")
has("DualSense menu rows: none (the menu pak is not installed)", "our rows are reported missing without the pak")
H.eq(writes, 0, "the probe writes nothing to the game")

menu_open = false
files = {}
path = p.run("R/probe.txt", "closed")
has = function(s, label) H.truthy((files[path] or ""):find(s, 1, true), label or s) end
has("settings menu widget: none", "with the menu closed it says how to capture it")

-- ESetting values that do not read as numbers: "unknown", never a false "NOT listed"
do
  local named = settings_list("OwSettingsList " .. names.settings_list, { item("EnableLightbar"), item("ControllerRumble") })
  local u2 = {
    FindFirstOf = function() return nil end, FindAllOf = function() return {} end,
    StaticFindObject = function(pp) if pp == names.settings_list then return named end end,
  }
  local g2 = game_mod.new{ ue = u2, log = L, clock = function() return 0 end }
  files = {}
  local p2 = probe_mod.new{ game = g2, log = L, ue = u2, clock = function() return 0 end, open = open }
  local t = files[p2.run("R/probe.txt", "names")] or ""
  H.truthy(t:find("EnableLightbar (210): unknown (no ESetting value read as a number)", 1, true), "unreadable values say unknown")
  H.eq(t:find("NOT listed", 1, true), nil, "and never NOT listed")
end

-- a null asset pointer is never asked its name
do
  local asked = false
  local null_asset = { IsValid = function() return false end, GetFullName = function() asked = true; error("null") end }
  local l3 = settings_list("OwSettingsList " .. names.settings_list, { item(209, 0, null_asset) })
  local u3 = {
    FindFirstOf = function() return nil end, FindAllOf = function() return {} end,
    StaticFindObject = function(pp) if pp == names.settings_list then return l3 end end,
  }
  local g3 = game_mod.new{ ue = u3, log = L, clock = function() return 0 end }
  files = {}
  local t = files[probe_mod.new{ game = g3, log = L, ue = u3, clock = function() return 0 end, open = open }.run("R/probe.txt", "null")] or ""
  H.eq(asked, false, "GetFullName is not called on an invalid object")
  H.truthy(t:find("ESetting 209 <- EnableAdaptiveTriggers, asset none", 1, true), "shown as none")
end

H.done("probe_settings")
