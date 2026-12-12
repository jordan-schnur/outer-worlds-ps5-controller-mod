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
H.list_eq(feed(S, { type = "pause" }), { "haptics pause" }, "pause while already released: only the haptics go quiet")
H.list_eq(feed(S, { type = "reload_end" }), {}, "still paused")
H.list_eq(feed(S, { type = "unpause" }), sorted(L_AIM, R_SEMI, "haptics resume"), "unpause restores")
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
H.list_eq(sorted(table.unpack(P:handle({ type = "pause" }))), sorted(L_OFF, R_OFF, "haptics pause"), "diffing resumes after a replay")
H.list_eq(sorted(table.unpack(P:replay())), sorted("haptics pause", "lightbar solid 0 255 0"), "replay while paused sends the light bar and the haptics pause")
H.list_eq(state.new():replay(), {}, "replay of an empty state")

-- light bar: priority, leave, defaults
local green = { PresentationEffect = 0, BaseColour = { R = 0, G = 255, B = 0 } }
local pulse = { PresentationEffect = 1, BaseColour = { R = 255, G = 0, B = 0 }, SecondaryColour = { R = 0, G = 0, B = 0 }, ColorCycleDuration = 2 }
local blue = { PresentationEffect = 0, BaseColour = { R = 0, G = 0, B = 255 } }
local B = state.new()
H.list_eq(feed(B, { type = "lightbar_enter", name = "MedKit", data = green }), { "lightbar solid 0 255 0" }, "enter")
H.list_eq(feed(B, { type = "lightbar_enter", name = "MedKit", data = green }), {}, "duplicate")
H.list_eq(feed(B, { type = "lightbar_enter", name = "TacticleTimeDilation", data = blue }), {}, "a med kit outranks time dilation (design guide 4c: its colour is brief)")
H.list_eq(feed(B, { type = "lightbar_enter", name = "ZyraniumPoisoning", data = pulse }), { "lightbar cycle 255 0 0 0 0 0 2" }, "poisoning outranks time dilation")
H.list_eq(feed(B, { type = "lightbar_enter", name = "NRayScanner", data = green }), {}, "a gadget does not outrank poisoning")
H.list_eq(feed(B, { type = "lightbar_leave", name = "ZyraniumPoisoning" }), { "lightbar solid 0 255 0" }, "leave falls to the next: the med kit")
H.list_eq(feed(B, { type = "lightbar_leave", name = "MedKit" }), { "lightbar solid 0 0 255" }, "then time dilation")
H.list_eq(feed(B, { type = "lightbar_leave", name = "TacticleTimeDilation" }), { "lightbar solid 0 255 0" }, "then a gadget")
H.list_eq(feed(B, { type = "lightbar_leave", name = "Unknown" }), {}, "leave of an unknown state")
H.list_eq(feed(B, { type = "lightbar_leave", name = "NRayScanner" }), { "lightbar reset" }, "all gone: reset")
H.list_eq(feed(B, { type = "lightbar_enter", name = "X", data = nil }), {}, "enter without data is ignored")
H.list_eq(feed(B, { type = "pause" }), { "haptics pause" }, "a pause does not change the light bar")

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

-- trigger feel: one line per weapon, not held back by reload; the DLL yields to the Off
do
  local auto = { mode = "automatic", interval = 100, count = 0, charge = 0 }
  local F_AUTO, F_OFF = "triggerfeel right automatic 100 0 0", "triggerfeel right off"
  local T = state.new()
  H.list_eq(feed(T, { type = "equip", fire = semi }), { R_SEMI }, "no feel: no triggerfeel line")
  H.list_eq(feed(T, { type = "equip", fire = semi, feel = auto }), { F_AUTO }, "feel sent with the weapon")
  H.list_eq(feed(T, { type = "reload_start" }), { R_OFF }, "reload releases the trigger, the feel stays")
  H.list_eq(feed(T, { type = "reload_end" }), { R_SEMI }, "and comes back alone")
  H.list_eq(feed(T, { type = "equip", disabled = true, feel = auto }), sorted(F_OFF, R_OFF), "Disabled: feel off")
  H.list_eq(feed(T, { type = "equip", fire = semi, feel = auto }), sorted(F_AUTO, R_SEMI), "back")
  H.list_eq(feed(T, { type = "unequip" }), sorted(F_OFF, R_OFF), "unequip: feel off")
  feed(T, { type = "equip", fire = semi, feel = auto })
  H.list_eq(T:replay(), sorted(F_AUTO, R_SEMI), "replay after reconnect resends the feel")
end
-- rechamber: the weapon is cycling after a shot; the fire trigger goes slack until it is ready (as for an empty magazine)
do
  local R = state.new()
  feed(R, { type = "equip", fire = semi, aim = aim })
  H.list_eq(feed(R, { type = "rechamber_start" }), { R_OFF }, "rechamber releases the fire trigger")
  H.list_eq(feed(R, { type = "rechamber_start" }), {}, "once")
  H.list_eq(feed(R, { type = "rechamber_end" }), { R_SEMI }, "the click returns when the cycle ends")
  feed(R, { type = "empty_start" })
  H.list_eq(feed(R, { type = "rechamber_start" }), {}, "already released for an empty magazine")
  H.list_eq(feed(R, { type = "empty_end" }), {}, "still cycling")
  H.list_eq(feed(R, { type = "rechamber_end" }), { R_SEMI }, "then back")
  H.list_eq(feed(R, { type = "rechamber_start" }), { R_OFF }, "again")
  H.list_eq(feed(R, { type = "unequip" }), { L_OFF }, "unequip: the aim trigger goes too")
  H.list_eq(feed(R, { type = "equip", fire = semi, aim = aim }), { L_AIM }, "a cycle in progress at equip keeps the fire trigger off")
end

-- blocking with a melee weapon: light left-trigger resistance, only when the option is on
do
  local BLOCK_L = "trigger left feedback 2 2"
  local melee_fire = { ProfileType = 2, FeedbackPosition = 3, FeedbackStrength = 2 }
  local K = state.new{ block_feel = true }
  H.list_eq(feed(K, { type = "equip", fire = melee_fire, melee = true }), { "trigger right feedback 3 2" }, "melee equipped: the game's profile, the left trigger off")
  H.list_eq(feed(K, { type = "block_start" }), { BLOCK_L }, "blocking gives the left trigger light resistance")
  H.list_eq(feed(K, { type = "block_start" }), {}, "once")
  H.list_eq(feed(K, { type = "reload_start" }), sorted("trigger right off", L_OFF), "a release hold wins over the block")
  H.list_eq(feed(K, { type = "reload_end" }), sorted("trigger right feedback 3 2", BLOCK_L), "and the block returns with the trigger")
  H.list_eq(feed(K, { type = "block_end" }), { L_OFF }, "the block ends")
  H.list_eq(feed(K, { type = "block_start" }), { BLOCK_L }, "again")
  H.list_eq(feed(K, { type = "equip", fire = semi, aim = aim, melee = false }), sorted(L_AIM, R_SEMI), "a ranged weapon uses its own aim profile, not the block")
  H.list_eq(feed(K, { type = "equip", fire = melee_fire, melee = true }), sorted(BLOCK_L, "trigger right feedback 3 2"), "back to melee: the block applies at once")
  local N = state.new()
  feed(N, { type = "equip", fire = melee_fire, melee = true })
  H.list_eq(feed(N, { type = "block_start" }), {}, "option off: nothing is sent")
end

-- pause (menu, conversation, cutscene): triggers released, haptics paused, light bar held steady
do
  local P2 = state.new()
  feed(P2, { type = "equip", fire = semi, aim = aim })
  H.list_eq(feed(P2, { type = "lightbar_enter", name = "MedKit", data = green }), { "lightbar solid 0 255 0" }, "pause: a state shows")
  H.list_eq(feed(P2, { type = "pause" }), sorted(L_OFF, R_OFF, "haptics pause"), "pause releases both triggers and pauses the haptics")
  H.list_eq(feed(P2, { type = "pause" }), {}, "pause is sent once")
  H.list_eq(feed(P2, { type = "lightbar_enter", name = "TacticleTimeDilation", data = blue }), {}, "the light bar holds steady while paused: no change in")
  H.list_eq(feed(P2, { type = "lightbar_leave", name = "MedKit" }), {}, "and none out")
  H.list_eq(feed(P2, { type = "unpause" }), sorted(L_AIM, R_SEMI, "haptics resume", "lightbar solid 0 0 255"), "unpause restores the triggers, the haptics and the light bar's current state")
  H.list_eq(feed(P2, { type = "level_change" }), sorted(L_OFF, R_OFF), "a level load does not pause the haptics by itself")
end
H.done("state")
