package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local state = require("ow2ds.state")

local semi = { bEnableTriggers = true, AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 }
local aim = { bEnableTriggers = true, AdaptiveTriggerProfile = "Feedback", FeedbackPosition = 3, FeedbackStrength = 2 }
local R_SEMI = "trigger right weapon 4 6 6"
local L_AIM = "trigger left feedback 3 2"

local all = {}
local function feed(S, ev)
  local lines = S:handle(ev)
  H.all_valid(lines, ev.type)
  for _, l in ipairs(lines) do all[#all + 1] = l end
  table.sort(lines)
  return lines
end
local function sorted(...) local t = { ... }; table.sort(t); return t end

local S = state.new()
H.list_eq(feed(S, { type = "unequip" }), {}, "nothing to send at start (holstered, DLL already off)")
H.list_eq(feed(S, { type = "equip", fire = semi, aim = aim }), sorted(L_AIM, R_SEMI), "equip sends both")
H.list_eq(feed(S, { type = "equip", fire = semi, aim = aim }), {}, "duplicate equip suppressed")
H.list_eq(feed(S, { type = "reload_start" }), sorted("trigger left off", "trigger right off"), "reload releases")
H.list_eq(feed(S, { type = "reload_start" }), {}, "duplicate reload")
H.list_eq(feed(S, { type = "pause" }), {}, "pause while already off")
H.list_eq(feed(S, { type = "reload_end" }), {}, "still paused after reload ends")
H.list_eq(feed(S, { type = "unpause" }), sorted(L_AIM, R_SEMI), "unpause restores")
H.list_eq(feed(S, { type = "death" }), sorted("trigger left off", "trigger right off"), "death releases")
H.list_eq(feed(S, { type = "revive" }), sorted(L_AIM, R_SEMI), "revive restores")
H.list_eq(feed(S, { type = "level_change" }), sorted("trigger left off", "trigger right off"), "level change releases")
H.list_eq(feed(S, { type = "level_entered" }), sorted(L_AIM, R_SEMI), "level entered restores")
H.list_eq(feed(S, { type = "unequip" }), sorted("trigger left off", "trigger right off"), "unequip releases")
H.list_eq(feed(S, { type = "reload_end" }), {}, "reload end while holstered")
H.list_eq(feed(S, { type = "equip", fire = semi }), { R_SEMI }, "equip with no aim profile leaves left off")
H.list_eq(feed(S, { type = "equip", fire = { bEnableTriggers = false }, aim = nil }), { "trigger right off" }, "disabled profile")
-- new weapon equipped while reloading stays released until reload ends
feed(S, { type = "reload_start" })
H.list_eq(feed(S, { type = "equip", fire = semi, aim = aim }), {}, "equip during reload sends nothing")
H.list_eq(feed(S, { type = "reload_end" }), sorted(L_AIM, R_SEMI), "reload end releases hold")

-- fallback by mode when the profile is unreadable
local F = state.new()
H.list_eq(feed(F, { type = "equip", mode = "Melee" }), { "trigger right feedback 5 3" }, "melee fallback: fire only")
H.list_eq(feed(F, { type = "equip", mode = "Disabled" }), { "trigger right off" }, "disabled mode")
H.list_eq(feed(F, { type = "equip" }), {}, "no profile no mode")
H.list_eq(feed(F, { type = "equip", fire = semi, mode = "Automatic" }), { R_SEMI }, "read fire profile does not invent an aim effect")

-- replay after reconnect
local P = state.new()
feed(P, { type = "equip", fire = semi, aim = aim })
feed(P, { type = "lightbar_enter", name = "MedKit", data = { PresentationEffect = "Solid", BaseColour = { R = 0, G = 1, B = 0 } } })
local rp = P:replay(); H.all_valid(rp, "replay")
H.list_eq((function() table.sort(rp); return rp end)(), sorted(L_AIM, R_SEMI, "lightbar solid 0 255 0"), "replay full state")
H.list_eq(P:handle({ type = "pause" }), sorted("trigger left off", "trigger right off") , "after replay, normal diffing")
local rp2 = P:replay(); H.list_eq(rp2, { "lightbar solid 0 255 0" }, "replay while triggers are released sends only the light bar")
local E = state.new(); H.list_eq(E:replay(), {}, "replay of empty state")

-- light bar
local B = state.new()
local green = { PresentationEffect = "Solid", BaseColour = { R = 0, G = 1, B = 0 } }
local pulse = { PresentationEffect = "TwoStateCycle", BaseColour = { R = 1, G = 0, B = 0 }, SecondaryColour = { R = 0, G = 0, B = 0 }, ColorCycleDuration = 1 }
H.list_eq(feed(B, { type = "lightbar_enter", name = "MedKit", data = green }), { "lightbar solid 0 255 0" }, "enter")
H.list_eq(feed(B, { type = "lightbar_enter", name = "MedKit", data = green }), {}, "duplicate enter")
H.list_eq(feed(B, { type = "lightbar_enter", name = "ZyraniumPoisoning", data = pulse }), { "lightbar cycle 255 0 0 0 0 0 1" }, "later state wins")
H.list_eq(feed(B, { type = "lightbar_leave", name = "ZyraniumPoisoning" }), { "lightbar solid 0 255 0" }, "leave falls back to earlier state")
H.list_eq(feed(B, { type = "lightbar_leave", name = "Unknown" }), {}, "leave of unknown state")
H.list_eq(feed(B, { type = "lightbar_leave", name = "MedKit" }), { "lightbar reset" }, "leave all resets")
H.list_eq(feed(B, { type = "lightbar_enter", name = "X", data = nil }), {}, "enter without data is ignored")
H.list_eq(feed(B, { type = "pause" }), {}, "light bar unaffected by pause")
local D = state.new{ default_lightbar = { 10, 20, 30 } }
H.list_eq(feed(D, { type = "health", fraction = 1 }), { "lightbar solid 10 20 30" }, "default colour is sent")
H.list_eq(D:replay(), { "lightbar solid 10 20 30" }, "default colour replays")

-- low health tint, off unless configured
local Hp = state.new{ low_health = 0.25 }
H.list_eq(feed(Hp, { type = "health", fraction = 0.9 }), {}, "healthy")
H.list_eq(feed(Hp, { type = "health", fraction = 0.1 }), { "lightbar cycle 255 0 0 40 0 0 1" }, "low health pulse")
H.list_eq(feed(Hp, { type = "health", fraction = 0.12 }), {}, "still low, no duplicate")
H.list_eq(feed(Hp, { type = "health", fraction = 0.8 }), { "lightbar reset" }, "recovered")
local Hn = state.new()
H.list_eq(feed(Hn, { type = "health", fraction = 0.01 }), {}, "no tint when unconfigured")
H.list_eq(feed(Hn, { type = "health", fraction = "x" }), {}, "garbage health")
H.list_eq(feed(Hn, { type = "bogus" }), {}, "unknown event")
H.list_eq(feed(Hn, {}), {}, "no type")
H.truthy(#all > 10, "validated a meaningful number of lines")
H.done("state")
