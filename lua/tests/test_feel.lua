package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local feel = require("ow2ds.feel")

-- seconds to whole milliseconds; anything not a time in (0, 5] s is unknown (0)
H.eq(feel.ms(0.1), 100, "0.1 s"); H.eq(feel.ms(0.0666), 67, "rounded"); H.eq(feel.ms(5), 5000, "5 s")
for _, bad in ipairs{ 0, -0.1, 5.01, 1 / 0, 0 / 0, "0.1", nil, {} } do H.eq(feel.ms(bad), 0, "unknown: " .. tostring(bad)) end

-- describe: the firing description from the fire mode's members
local d = feel.describe("Automatic", { ShotTime = 0.1 })
H.eq(d.mode, "automatic", "mode token"); H.eq(d.interval, 100, "interval from ShotTime"); H.eq(d.count, 0, "no count"); H.eq(d.charge, 0, "no charge")
d = feel.describe("Burst", { ShotTime = 0.5, ShotsPerBurst = 3, BurstDuration = 0.24 })
H.eq(d.interval, 80, "burst interval from BurstDuration / ShotsPerBurst"); H.eq(d.count, 3, "burst count")
d = feel.describe("Burst", { ShotTime = 0.09, ShotsPerBurst = 3 })
H.eq(d.interval, 90, "no burst duration: ShotTime"); H.eq(d.count, 3, "count")
d = feel.describe("Burst", { ShotsPerBurst = 40, BurstDuration = 0.5 })
H.eq(d.count, 0, "an implausible count is unknown"); H.eq(d.interval, 0, "and no interval without a count or ShotTime")
d = feel.describe("Charge", { ShotTime = 0.6, ChargeDuration = 1.5 })
H.eq(d.mode, "charge", "charge"); H.eq(d.charge, 1500, "charge time")
H.eq(feel.describe("BurstCharge", { ChargeDuration = 31 }).charge, 0, "charge past 30 s is unknown")
H.eq(feel.describe("Melee", nil).mode, "melee", "melee needs no members")
H.eq(feel.describe("SemiAutomatic", {}).interval, 0, "nothing read: all unknown")
H.eq(feel.describe("Custom", {}), nil, "Custom has no firing description")
H.eq(feel.describe(nil, {}), nil, "unknown mode")

-- lines
H.eq(feel.line("right", feel.describe("Burst", { ShotsPerBurst = 3, BurstDuration = 0.24 })), "triggerfeel right burst 80 3 0", "line")
H.eq(feel.line("right", nil), "triggerfeel right off", "off")
H.eq(feel.line("middle", nil), nil, "bad side")
H.all_valid({ feel.line("right", feel.describe("Charge", { ChargeDuration = 1.5 })), feel.line("left", nil) }, "feel")


-- the per-weapon table (ow2ds_feel.lua, from tools/trigger-feel.py)
local good = { format = 1, weapons = {
  ["2:4754"] = { mode = "automatic", interval = 133, count = 0, charge = 0, amp = 5, freq = 38, kick_ms = 46, strength = 6, start = 4, ["end"] = 6, family = "F" },
  ["2:10"] = { mode = "melee", interval = 0, count = 0, charge = 0, amp = 0, freq = 0, kick_ms = 0, strength = 3, start = 0, ["end"] = 0 },
} }
H.eq(#feel.validate(good), 0, "a good table is valid")
local bad = { format = 1, weapons = { ["x"] = { mode = "automatic" }, ["2:1"] = { mode = "fast", interval = -1, amp = 99 }, ["2:2"] = "no" } }
local errs = feel.validate(bad)
H.truthy(#errs >= 4, "bad key, bad mode, bad numbers, bad entry: " .. #errs)
H.truthy(errs[1]:find("weapons", 1, true) ~= nil, "errors name the path")
H.truthy(#feel.validate({ format = 2, weapons = {} }) > 0, "wrong format")
H.truthy(#feel.validate(nil) > 0, "not a table")
H.truthy(#feel.validate({ format = 1, weapons = { ["1:1"] = { mode = "automatic", amp = 3.0 } } }) > 0, "a float would print as 3.0: rejected")

-- apply: the live timing stands, the table fills in what was not read and adds the per-weapon numbers
local live = feel.describe("Automatic", { ShotTime = 0.12 })
local t = feel.apply(live, good.weapons["2:4754"], false)
H.eq(t.interval, 120, "the live interval wins"); H.eq(t.amp, 5, "amp"); H.eq(t.freq, 38, "freq"); H.eq(t.kick_ms, 46, "kick")
H.eq(t.strength, 6, "strength"); H.eq(t.start, 4, "start"); H.eq(t["end"], 6, "end")
H.eq(feel.line("right", t), "triggerfeel right automatic 120 0 0 5 38 46 6 4 6", "a line with per-weapon numbers")
t = feel.apply(feel.describe("Automatic", {}), good.weapons["2:4754"], false)
H.eq(t.interval, 133, "an unread interval comes from the table")
t = feel.apply(feel.describe("Automatic", { ShotTime = 0.12 }), good.weapons["2:4754"], true)
H.eq(t.strength, 0, "a game's own per-weapon profile keeps its break"); H.eq(t.start, 0, "start"); H.eq(t["end"], 0, "end")
H.eq(t.amp, 5, "but the kick is still the table's")
H.eq(feel.line("right", feel.apply(live, nil, false)), "triggerfeel right automatic 120 0 0", "no entry: timing only")
H.eq(feel.apply(nil, good.weapons["2:4754"], false), nil, "no description: nothing")
H.eq(feel.line("right", feel.apply(feel.describe("Melee", nil), good.weapons["2:10"], false)), "triggerfeel right melee 0 0 0 0 0 0 3 0 0", "melee strength")
H.all_valid({ feel.line("right", feel.apply(live, good.weapons["2:4754"], false)) }, "feel")

-- beam weapons: a continuous buzz, not a pulse per round
do
  local auto = feel.describe("Automatic", { ShotTime = 0.16 })
  H.eq(feel.line("right", auto), "triggerfeel right automatic 160 0 0", "the spin beam's own 0.16 s interval would pulse")
  for _, id in ipairs{ "Weapon_SPCL_Spinbeam_Base_C /Game/Maps/L.L:PersistentLevel.Pawn.Weapon_SPCL_Spinbeam_Base_C_0", "Weapon_SPCL_Spinbeam_Unique_ZyraniumRay_C /Game/x", "Weapon_LMG_Slowbeam_Unique_ChainsparkCannon_C /Game/x" } do
    H.eq(feel.line("right", feel.beam(auto, id)), "triggerfeel right automatic 50 0 0", "continuous: " .. id:match("^(%S+)"))
  end
  H.eq(feel.line("right", feel.beam(auto, "Weapon_AR_Standard_BASE_C /Game/x")), "triggerfeel right automatic 160 0 0", "a rifle keeps its interval")
  H.eq(feel.line("right", feel.beam(auto, "Weapon_SPCL_Minigun_Unique_Base_C /Game/x")), "triggerfeel right automatic 160 0 0", "the minigun is not a beam")
  H.eq(auto.interval, 160, "the description is not changed")
  local tuned = feel.apply(auto, good.weapons["2:4754"], false)
  H.eq(feel.line("right", feel.beam(tuned, "Weapon_SPCL_Spinbeam_Base_C /x")), "triggerfeel right automatic 50 0 0 5 38 46 6 4 6", "the per-weapon numbers are kept")
  H.eq(feel.beam(nil, "Weapon_SPCL_Spinbeam_Base_C /x"), nil, "no description")
  H.eq(feel.beam(auto, nil), auto, "no id")
  local semi = feel.describe("SemiAutomatic", { ShotTime = 0.2 })
  H.eq(feel.beam(semi, "Weapon_SPCL_Spinbeam_Base_C /x").interval, 200, "only an automatic is made continuous")
  H.all_valid({ feel.line("right", feel.beam(auto, "Weapon_SPCL_Spinbeam_Base_C /x")) }, "beam")
end

H.done("test_feel")
