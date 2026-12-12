package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local log = require("ow2ds.log")

-- The probe and glyph layers must survive a build where none of the names exist.
local function layers(ue)
  local L = log.new{ print = function() end, level = "debug" }
  local game = require("ow2ds.game").new{ ue = ue, log = L }
  return game, L
end

for label, ue in pairs{
  empty = {},
  nils = { FindFirstOf = function() end, FindAllOf = function() end, StaticFindObject = function() end },
  raising = { FindFirstOf = function() error("x") end, FindAllOf = function() error("x") end, StaticFindObject = function() error("x") end },
} do
  local game, L = layers(ue)
  local text
  local probe = require("ow2ds.probe").new{ game = game, log = L, ue = ue, open = function()
    return { write = function(self, s) text = s end, close = function() end }
  end }
  H.truthy(pcall(probe.run, "report.txt"), "probe does not raise: " .. label)
  H.truthy(text and text:find("OW2DualSense probe report", 1, true), "probe writes a report: " .. label)
  H.truthy(text:find("not found", 1, true) or text:find("none", 1, true), "probe records misses: " .. label)
  local ok, res = pcall(function() return require("ow2ds.glyphs").new{ game = game, log = L }.apply() end)
  H.truthy(ok, "glyphs do not raise: " .. label)
  H.eq(res, false, "glyphs report no success: " .. label)
  H.truthy(pcall(function() return game.snapshot{ triggers = true, lightbar = true, colour = "auto" } end), "snapshot does not raise: " .. label)
  local snap = game.snapshot{ triggers = true, lightbar = true, colour = "auto" }
  H.eq(snap.weapon, nil, "no weapon: " .. label)
  H.eq(snap.lightbar, nil, "no light bar: " .. label)
end

-- probe on an unwritable path
local game, L = layers({})
local probe = require("ow2ds.probe").new{ game = game, log = L, ue = {}, open = function() return nil, "denied" end }
H.eq(probe.run("x"), false, "unwritable path reported")
-- the probe expands maps in a data asset
local map = { ForEach = function(self, cb) cb("MedKit", 1); cb("NRayScanner", 2) end }
local asset = { IsValid = function() return true end, GetFullName = function() return "FakeAsset" end, LightBarStates = map }
asset.GetClass = function() return { ForEachProperty = function(self, cb) cb({ GetFName = function() return { ToString = function() return "LightBarStates" end } end, GetFullName = function() return "MapProperty LightBarStates" end }) end, ForEachFunction = function() end } end
local ue = { FindAllOf = function(c) if c == "ArkansasLightBarData" then return { asset } end end }
local g2, L2 = layers(ue)
local report
require("ow2ds.probe").new{ game = g2, log = L2, ue = ue, open = function() return { write = function(_, s) report = s end, close = function() end } end }.run("r.txt")
H.truthy(report:find("[MedKit]=1", 1, true) and report:find("[NRayScanner]=2", 1, true), "probe expands map contents")
-- glyphs against a fake CommonInput subsystem
do
  local name, sets = "Generic", {}
  local sub = { IsValid = function() return true end, GetFullName = function() return "CommonInputSubsystem /Game/Fake.Sub_0" end }
  function sub:GetCurrentGamepadName() return name end
  function sub:SetGamepadInputType(n) sets[#sets + 1] = n; if n == "PS5Pad" then name = n end end
  local data = { IsValid = function() return true end, GetFullName = function() return "SonyControllerIcons_C /Game/UI/SonyControllerIcons" end, GamepadName = "PS5Pad" }
  local cdo = { IsValid = function() return true end, GetFullName = function() return "CommonInputSubsystem Default__CommonInputSubsystem" end }
  local gue = { FindAllOf = function(c)
    if c == "CommonInputSubsystem" then return { cdo, sub } end
    if c == "SonyControllerIcons_C" then return { data } end
  end }
  local game, L = layers(gue)
  local now = 0
  local gl = require("ow2ds.glyphs").new{ game = game, log = L, clock = function() return now end }
  gl.maintain()
  H.eq(#sets, 0, "maintain does nothing before the first apply")
  H.eq(gl.apply(), true, "CommonInput switch applies")
  H.eq(sets[1], "PS5Pad", "discovered name is tried first")
  H.eq(#sets, 1, "one set call")
  now = 1; gl.maintain(); now = 3; gl.maintain()
  H.eq(#sets, 1, "no calls while the name holds")
  name = "Generic"; now = 4; gl.maintain()
  H.eq(#sets, 1, "reverted inside the 5s limit: not re-applied")
  now = 6; gl.maintain()
  H.eq(#sets, 2, "re-applied after the limit")
  H.eq(name, "PS5Pad", "name back to Sony")
  sub.SetGamepadInputType = function(self, n) sets[#sets + 1] = n end
  name = "Generic"; now = 20; gl.maintain()
  H.eq(name, "Generic", "refused switch leaves the original name")
  local before = #sets
  now = 40; gl.maintain()
  H.eq(#sets, before, "a refusal backs off")
end

H.done("ue_layers")
