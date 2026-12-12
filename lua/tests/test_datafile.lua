package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local df = require("ow2ds.datafile")
local profile = require("ow2ds.profile")
local lightbar = require("ow2ds.lightbar")
local dt = require("ow2ds.datatables")

local GOOD = [[
-- generated
return {
  format = 1,
  triggers = {
    common = {
      [5] = { MainFireProfile = { ProfileType = 4, WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 },
              AlternativeFireProfile = { ProfileType = 2, FeedbackPosition = 3, FeedbackStrength = 2 } },
      [2] = { MainFireProfile = { ProfileType = 3, VibrationPosition = 2, VibrationAmplitude = 4, VibrationFrequency = 30 } },
      [6] = { MainFireProfile = { ProfileType = 5, MultiPosFBStrengths = { 3, 3, 3, 3, 3, 3, 3, 3, 3, 3 } } },
    },
    custom = {
      { StringTableID = 2, StringID = 4740, MainFireProfile = { ProfileType = 4, WeaponStartPos = 3, WeaponEndPos = 5, WeaponStrength = 8 } },
    },
  },
  lightbar = {
    DefaultColour = { R = 10, G = 20, B = 30 },
    LightBarStates = {
      [1] = { PresentationEffect = 0, BaseColour = { R = 0, G = 255, B = 0 } },
      [2] = { PresentationEffect = 1, BaseColour = { R = 255, G = 0, B = 0 }, SecondaryColour = { R = 0, G = 0, B = 0 }, ColorCycleDuration = 2.5 },
    },
    DamageLightBarData = { [3] = { R = 255, G = 0, B = 0 } },
  },
}
]]

local t, err = df.parse(GOOD)
H.truthy(t, "parses: " .. tostring(err))
H.list_eq(df.validate(t), {}, "a good file validates")
local data = df.to_data(t)
H.eq(data.triggers.counts.common, 3, "three common entries"); H.eq(data.triggers.counts.custom, 1, "one custom entry")
H.eq(data.triggers.common.SemiAutomatic.main.WeaponStartPos, 4, "key 5 is SemiAutomatic")
H.eq(data.triggers.common.Automatic.main.VibrationFrequency, 30, "key 2 is Automatic")
-- selection works exactly as with game data, keyed on the pair of numbers whatever the table name
local sel = dt.select(data.triggers, "Burst", { StringTableID = 2, StringID = 4740, StringTableName = "None" })
H.eq(sel.fire.WeaponStrength, 8, "custom entry matches the runtime key with an unreliable table name")
sel = dt.select(data.triggers, "SemiAutomatic", { StringTableID = 9, StringID = 9 })
H.eq(sel.aim.FeedbackPosition, 3, "common entry by mode; alternative profile is the left trigger")
-- profiles produce valid lines
H.all_valid({ profile.to_line("right", sel.fire), profile.to_line("left", sel.aim), profile.to_line("right", data.triggers.common.BurstCharge.main) }, "from file")
H.eq(profile.to_line("right", data.triggers.common.BurstCharge.main), "trigger right multifeedback 3 3 3 3 3 3 3 3 3 3", "one value for all zones")
H.eq(data.lightbar.default[3], 30, "default colour"); H.eq(data.lightbar.states.MedKit.BaseColour.G, 255, "state 1 is MedKit")
H.eq(lightbar.to_line(data.lightbar.states.TacticleTimeDilation), "lightbar cycle 255 0 0 0 0 0 2.5", "cycle state")
H.eq(data.lightbar.damage[3][1], 255, "damage colour")
H.all_valid({ lightbar.to_line(data.lightbar.states.MedKit) }, "lightbar from file")

-- sections are independent
local only_lb = df.to_data({ format = 1, lightbar = t.lightbar })
H.eq(only_lb.triggers, nil, "no triggers section: none"); H.truthy(only_lb.lightbar, "light bar still loads")

-- every kind of mistake is reported with the path of the field
local function errors(mutate)
  local c = df.parse(GOOD); mutate(c)
  return table.concat(df.validate(c), " | ")
end
H.truthy(errors(function(c) c.format = 2 end):find("format: must be 1", 1, true), "format")
H.truthy(errors(function(c) c.triggers.common[9] = {} end):find("triggers.common[9]: the key must be an EAdaptiveTriggerMode number", 1, true), "bad common key")
H.truthy(errors(function(c) c.triggers.common[5].MainFireProfile.ProfileType = 77 end):find("triggers.common[5].MainFireProfile.ProfileType", 1, true), "bad profile type, with its path")
H.truthy(errors(function(c) c.triggers.common[5].MainFireProfile.WeaponStrength = 1.5 end):find("WeaponStrength: must be an integer", 1, true), "non-integer field")
H.truthy(errors(function(c) c.triggers.custom[1].StringID = "x" end):find("triggers.custom[1].StringID", 1, true), "custom id")
H.truthy(errors(function(c) c.triggers.common[6].MainFireProfile.MultiPosFBStrengths = "x" end):find("MultiPosFBStrengths: must be a list of ten integers", 1, true), "multi value")
H.truthy(errors(function(c) c.triggers.common[6].MainFireProfile.MultiPosFBStrengths = { 1, 2, 3 } end):find("MultiPosFBStrengths[4]", 1, true), "a short zone list names the missing zone")
H.truthy(errors(function(c) c.lightbar.DefaultColour.R = 300 end):find("lightbar.DefaultColour.R: must be an integer 0-255", 1, true), "colour range")
H.truthy(errors(function(c) c.lightbar.LightBarStates[1].PresentationEffect = 9 end):find("PresentationEffect", 1, true), "effect")
H.truthy(errors(function(c) c.lightbar.LightBarStates[8] = {} end):find("LightBarStates[8]: the key must be an ELightBarStateName number", 1, true), "state key")
H.truthy(errors(function(c) c.lightbar.LightBarStates[2].ColorCycleDuration = -1 end):find("ColorCycleDuration", 1, true), "duration")
H.truthy(errors(function(c) c.triggers, c.lightbar = nil, nil end):find("neither", 1, true), "empty file")
H.list_eq(df.validate("junk"), { "the file must return a table" }, "not a table")

-- the file is evaluated with no globals, and bad text is an error, not a raise
H.eq((df.parse("return { x = os.execute('echo hi') }")), nil, "a data file cannot call anything")
H.eq((df.parse("return {")), nil, "syntax error"); H.eq((df.parse("return 5")), nil, "not a table"); H.eq((df.parse(nil)), nil, "nil text")
local _, perr = df.parse("error('x')"); H.truthy(perr, "a raising chunk is an error")
-- reading through an injected open
local function fake_open(content) return function(p, mode) if content == nil then return nil end return { read = function() return content end, close = function() end } end end
H.truthy(df.read("p", fake_open(GOOD)), "read"); local r, e = df.read("p", fake_open(nil)); H.eq(r, nil, "missing file"); H.eq(e, "not found", "says so")
H.done("datafile")
