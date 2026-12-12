package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local state = require("ow2ds.state")

local semi = { ProfileType = 4, WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 }
local aim = { ProfileType = 2, FeedbackPosition = 3, FeedbackStrength = 2 }
local R_SEMI, L_AIM = "trigger right weapon 4 6 6", "trigger left feedback 3 2"
local L_OFF, R_OFF = "trigger left off", "trigger right off"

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
H.list_eq(feed(S, { type = "unequip" }), {}, "nothing at start (no weapon, DLL already off)")
H.list_eq(feed(S, { type = "equip", fire = semi, aim = aim }), sorted(L_AIM, R_SEMI), "equip sends both")
H.list_eq(feed(S, { type = "equip", fire = semi, aim = aim }), {}, "duplicate suppressed")
H.list_eq(feed(S, { type = "reload_start" }), sorted(L_OFF, R_OFF), "reload releases")
H.list_eq(feed(S, { type = "reload_start" }), {}, "duplicate reload")
H.list_eq(feed(S, { type = "pause" }), {}, "pause while already released")
H.list_eq(feed(S, { type = "reload_end" }), {}, "still paused")
H.list_eq(feed(S, { type = "unpause" }), sorted(L_AIM, R_SEMI), "unpause restores")
H.list_eq(feed(S, { type = "holster" }), sorted(L_OFF, R_OFF), "holster releases")
H.list_eq(feed(S, { type = "unholster" }), sorted(L_AIM, R_SEMI), "unholster restores")
H.list_eq(feed(S, { type = "death" }), sorted(L_OFF, R_OFF), "death releases")
H.list_eq(feed(S, { type = "revive" }), sorted(L_AIM, R_SEMI), "revive restores")
H.list_eq(feed(S, { type = "level_change" }), sorted(L_OFF, R_OFF), "level change releases")
H.list_eq(feed(S, { type = "level_entered" }), sorted(L_AIM, R_SEMI), "level entered restores")
H.list_eq(feed(S, { type = "unequip" }), sorted(L_OFF, R_OFF), "unequip releases")
H.list_eq(feed(S, { type = "reload_end" }), {}, "reload end with no weapon")
H.list_eq(feed(S, { type = "equip", fire = semi }), { R_SEMI }, "no alternative profile leaves the aim trigger off")
H.list_eq(feed(S, { type = "equip", fire = { ProfileType = 0 }, aim = nil }), { R_OFF }, "profile None is off")
H.list_eq(feed(S, { type = "equip", disabled = true }), {}, "Disabled mode sends nothing")
H.list_eq(feed(S, { type = "equip", fire = semi, aim = aim }), sorted(L_AIM, R_SEMI), "weapon back")
feed(S, { type = "reload_start" })
H.list_eq(feed(S, { type = "equip", fire = semi, aim = aim }), {}, "equip during a reload sends nothing")
H.list_eq(feed(S, { type = "reload_end" }), sorted(L_AIM, R_SEMI), "reload end restores")
H.list_eq(feed(S, { type = "bogus" }), {}, "unknown event")
H.list_eq(feed(S, {}), {}, "no type")
H.eq(#S:handle(nil), 0, "nil event")

-- empty magazine: the fire trigger only
local E = state.new()
feed(E, { type = "equip", fire = semi, aim = aim })
H.list_eq(feed(E, { type = "empty_start" }), { R_OFF }, "an empty magazine releases the fire trigger")
H.list_eq(feed(E, { type = "empty_start" }), {}, "duplicate")
H.list_eq(feed(E, { type = "reload_start" }), { L_OFF }, "a reload then releases the aim trigger too")
H.list_eq(feed(E, { type = "reload_end" }), { L_AIM }, "reload end: the aim trigger returns, the fire trigger stays released while empty")
H.list_eq(feed(E, { type = "empty_end" }), { R_SEMI }, "refilled: the fire trigger returns")

-- replay after reconnect
local P = state.new()
feed(P, { type = "equip", fire = semi, aim = aim })
feed(P, { type = "lightbar_enter", name = "MedKit", data = { PresentationEffect = 0, BaseColour = { R = 0, G = 255, B = 0 } } })
local rp = P:replay(); H.all_valid(rp, "replay"); table.sort(rp)
H.list_eq(rp, sorted(L_AIM, R_SEMI, "lightbar solid 0 255 0"), "replay sends the full current state")
H.list_eq(P:handle({ type = "pause" }), sorted(L_OFF, R_OFF), "diffing resumes after a replay")
H.list_eq(P:replay(), { "lightbar solid 0 255 0" }, "replay while released sends only the light bar")
H.list_eq(state.new():replay(), {}, "replay of an empty state")

-- light bar: priority, leave, defaults
local green = { PresentationEffect = 0, BaseColour = { R = 0, G = 255, B = 0 } }
local pulse = { PresentationEffect = 1, BaseColour = { R = 255, G = 0, B = 0 }, SecondaryColour = { R = 0, G = 0, B = 0 }, ColorCycleDuration = 2 }
local blue = { PresentationEffect = 0, BaseColour = { R = 0, G = 0, B = 255 } }
local B = state.new()
H.list_eq(feed(B, { type = "lightbar_enter", name = "MedKit", data = green }), { "lightbar solid 0 255 0" }, "enter")
H.list_eq(feed(B, { type = "lightbar_enter", name = "MedKit", data = green }), {}, "duplicate")
H.list_eq(feed(B, { type = "lightbar_enter", name = "TacticleTimeDilation", data = blue }), { "lightbar solid 0 0 255" }, "time dilation outranks a med kit")
H.list_eq(feed(B, { type = "lightbar_enter", name = "ZyraniumPoisoning", data = pulse }), { "lightbar cycle 255 0 0 0 0 0 2" }, "poisoning outranks time dilation")
H.list_eq(feed(B, { type = "lightbar_enter", name = "NRayScanner", data = green }), {}, "a gadget does not outrank poisoning")
H.list_eq(feed(B, { type = "lightbar_leave", name = "ZyraniumPoisoning" }), { "lightbar solid 0 0 255" }, "leave falls to the next")
H.list_eq(feed(B, { type = "lightbar_leave", name = "TacticleTimeDilation" }), { "lightbar solid 0 255 0" }, "then a gadget or the med kit")
H.list_eq(feed(B, { type = "lightbar_leave", name = "Unknown" }), {}, "leave of an unknown state")
feed(B, { type = "lightbar_leave", name = "NRayScanner" })
H.list_eq(feed(B, { type = "lightbar_leave", name = "MedKit" }), { "lightbar reset" }, "all gone: reset")
H.list_eq(feed(B, { type = "lightbar_enter", name = "X", data = nil }), {}, "enter without data is ignored")
H.list_eq(feed(B, { type = "pause" }), {}, "light bar unaffected by pause")

local D = state.new()
-- The resting colour goes to the DLL as `lightbar resting`, which shows it on `lightbar reset`
-- unless the player chose [lightbar] resting = custom there.
H.list_eq(feed(D, { type = "lightbar_default", rgb = { 10, 20, 30 } }), { "lightbar resting 10 20 30" }, "the game's default colour is sent as the resting colour")
H.list_eq(feed(D, { type = "lightbar_enter", name = "MedKit", data = green }), { "lightbar solid 0 255 0" }, "a state replaces it")
H.list_eq(feed(D, { type = "lightbar_leave", name = "MedKit" }), { "lightbar reset" }, "and the light bar rests again")
H.list_eq(D:replay(), { "lightbar resting 10 20 30" }, "a reconnect resends the resting colour")
local C = state.new{ default_lightbar = { 1, 2, 3 } }
H.list_eq(feed(C, { type = "lightbar_default", rgb = { 10, 20, 30 } }), { "lightbar resting 1 2 3" }, "the configured default wins over the game's")
H.list_eq(C:replay(), { "lightbar resting 1 2 3" }, "the configured default is the resting colour")
H.truthy(#all > 10, "validated a meaningful number of lines")
H.done("state")
