package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local dt = require("ow2ds.datatables")
local td = require("ow2ds.tabledump")

local P1 = { ProfileType = 4, WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 5 }
local P2 = { ProfileType = 2, FeedbackPosition = 3, FeedbackStrength = 2 }
local P3 = { ProfileType = 3, VibrationPosition = 2, VibrationAmplitude = 4, VibrationFrequency = 30 }
local loc = { StringTableID = 12, StringID = 345, StringTableName = "Weapons" }

H.eq(dt.loc_key(loc), "12:345", "loc key is the pair of numbers")
H.eq(dt.loc_key({ StringTableID = 12 }), nil, "partial loc"); H.eq(dt.loc_key(nil), nil, "nil loc")
H.eq(dt.loc_key({ StringTableID = 1, StringID = 2 }), "1:2", "no table name")
H.eq(dt.loc_key({ StringTableID = 1, StringID = 2, StringTableName = "None" }), "1:2", "an unreliable table name is ignored")

local data = dt.triggers{
  common = { { key = 5, value = { MainFireProfile = P1, AlternativeFireProfile = P2 } }, { key = "Automatic", value = { MainFireProfile = P3, AlternativeFireProfile = P2 } },
             { key = "EAdaptiveTriggerMode::Burst", value = { MainFireProfile = P1 } }, { key = 99, value = { MainFireProfile = P1 } }, { key = 2, value = "junk" } },
  custom = { { key = loc, value = { MainFireProfile = P3, AlternativeFireProfile = P1 } }, { key = { StringID = 1 }, value = { MainFireProfile = P1 } } },
}
H.eq(data.counts.common, 3, "three usable common entries (numbers and names, bad ones dropped)")
H.eq(data.counts.custom, 1, "one usable custom entry")
H.eq(data.common.SemiAutomatic.main, P1, "numeric key 5 is SemiAutomatic")
H.eq(data.common.Automatic.main, P3, "name key")
H.eq(data.common.Burst.alt, nil, "an entry with no alt profile")

local r = dt.select(data, "SemiAutomatic", nil)
H.eq(r.fire, P1, "main fire profile goes to the fire trigger"); H.eq(r.aim, P2, "alternative goes to the aim trigger"); H.eq(r.source, "common SemiAutomatic", "source")
r = dt.select(data, "Automatic", loc)
H.eq(r.fire, P3, "custom entry wins over common"); H.eq(r.aim, P1, "custom alt"); H.truthy(r.source:find("custom", 1, true), "custom source")
r = dt.select(data, "Burst", { StringTableID = 1, StringID = 1 })
H.eq(r.source, "common Burst", "unknown name falls back to the mode")
H.eq(dt.select(data, "Melee", nil), nil, "no melee entry: nothing")
H.eq(dt.select(data, nil, nil), nil, "no mode and no name: nothing")
H.eq(dt.select(data, "Disabled", nil).disabled, true, "Disabled mode")
H.eq(dt.select(nil, "Burst", nil), nil, "no data")
H.eq(dt.triggers(nil).counts.common, 0, "nil raw")

local bars = dt.lightbar{
  default = { R = 10, G = 20, B = 30, A = 255 },
  states = { { key = 1, value = { PresentationEffect = 0, BaseColour = { R = 0, G = 255, B = 0 } } }, { key = "NRayScanner", value = { PresentationEffect = 0 } }, { key = 77, value = {} } },
  damage = { { key = 3, value = { R = 255, G = 0, B = 0 } }, { key = "x", value = { R = 1, G = 1, B = 1 } } },
}
H.eq(bars.default[2], 20, "default colour"); H.truthy(bars.states.MedKit and bars.states.NRayScanner, "states by name"); H.eq(bars.states[77], nil, "unknown state dropped")
H.eq(bars.damage[3][1], 255, "damage colour by enum number"); H.eq(next(dt.lightbar(nil).states), nil, "nil raw")

local lines = td.lines({ b = { 1, 2 }, a = "x", c = true }, { label = "t" })
H.eq(lines[1], "t:", "label"); H.eq(lines[2], "  a = \"x\"", "sorted string key"); H.eq(lines[3], "  b:", "nested")
H.eq(#td.lines({}, {}), 1, "empty table")
local big = {}; for i = 1, 100 do big[i] = i end
local capped = td.lines(big, { max_lines = 10 }); H.eq(#capped, 11, "line cap notes truncation")
H.truthy(dt.explain(data, "Melee", nil):find("could not be read", 1, true), "explain: unreadable name")
H.truthy(dt.explain(data, "Melee", { StringTableID = 9, StringID = 9 }):find("no key 9:9", 1, true), "explain: custom miss")
H.truthy(dt.explain(data, "Melee", { StringTableID = 9, StringID = 9 }):find("no entry for mode Melee", 1, true), "explain: common miss")
H.truthy(dt.explain(data, nil, nil):find("trigger mode could not be determined", 1, true), "explain: no mode")
H.truthy(dt.explain(nil, "Melee", nil):find("no trigger data", 1, true), "explain: no data")
H.eq(dt.asset_path("/Game/Data/A.A"), "/Game/Data/A.A", "plain path")
H.eq(dt.asset_path("AdaptiveTriggerDataAsset /Game/Data/A.A"), "/Game/Data/A.A", "full name reduced to the path")
H.eq(dt.asset_path("TrivialObject: 0000"), nil, "not a path"); H.eq(dt.asset_path(nil), nil, "nil"); H.eq(dt.asset_path(""), nil, "empty")
H.done("datatables")
