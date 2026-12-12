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
  H.eq(next(game.snapshot{ triggers = true, lightbar = true, colour = "auto" }), nil, "snapshot is empty: " .. label)
end

-- probe on an unwritable path
local game, L = layers({})
local probe = require("ow2ds.probe").new{ game = game, log = L, ue = {}, open = function() return nil, "denied" end }
H.eq(probe.run("x"), false, "unwritable path reported")
H.done("ue_layers")
