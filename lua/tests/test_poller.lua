package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local poller = require("ow2ds.poller")

local function types(evs) local t = {}; for _, e in ipairs(evs) do t[#t + 1] = e.type .. (e.name and (":" .. e.name) or "") end; return t end
local fire = { ProfileType = 4, WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 }
local function W(id, f) return { id = id, fire = f or fire } end

local P = poller.new()
H.list_eq(types(P:events({})), { "unequip" } and {}, "empty snapshot: nothing yet")
H.list_eq(types(P:events({ weapon = W("A") })), { "equip" }, "equip")
H.list_eq(types(P:events({ weapon = W("A") })), {}, "unchanged")
H.list_eq(types(P:events({ weapon = W("A", { ProfileType = 4, WeaponStartPos = 3, WeaponEndPos = 6, WeaponStrength = 6 }) })), { "equip" }, "profile change re-equips")
H.list_eq(types(P:events({ weapon = W("B") })), { "equip" }, "other weapon")
H.list_eq(types(P:events({ weapon = W("B"), reloading = true })), { "reload_start" }, "reload start")
H.list_eq(types(P:events({ weapon = W("B"), reloading = true })), {}, "reload steady")
H.list_eq(types(P:events({ weapon = W("B"), reloading = false })), { "reload_end" }, "reload end")
H.list_eq(types(P:events({ weapon = W("B"), reloading = nil })), {}, "unknown keeps the last value")
H.list_eq(types(P:events({ weapon = W("B"), holstered = true })), { "holster" }, "holster")
H.list_eq(types(P:events({ weapon = W("B"), holstered = false })), { "unholster" }, "unholster")
H.list_eq(types(P:events({ weapon = W("B"), empty = true })), { "empty_start" }, "empty")
H.list_eq(types(P:events({ weapon = W("B"), empty = false })), { "empty_end" }, "refilled")
H.list_eq(types(P:events({ weapon = W("B"), paused = true })), { "pause" }, "pause")
H.list_eq(types(P:events({ weapon = W("B"), paused = false })), { "unpause" }, "unpause")
H.list_eq(types(P:events({ weapon = W("B"), rechambering = true })), { "rechamber_start" }, "rechamber start")
H.list_eq(types(P:events({ weapon = W("B"), rechambering = true })), {}, "rechamber steady")
H.list_eq(types(P:events({ weapon = W("B"), rechambering = false })), { "rechamber_end" }, "rechamber end")
H.list_eq(types(P:events({ weapon = W("B"), blocking = true })), { "block_start" }, "block start")
H.list_eq(types(P:events({ weapon = W("B"), blocking = false })), { "block_end" }, "block end")
H.list_eq(types(poller.new():events({ weapon = { id = "B", fire = fire, melee = true } })), { "equip" }, "a melee weapon equips")
H.list_eq(types((function() local Q = poller.new(); Q:events({ weapon = { id = "B", fire = fire } }); return Q:events({ weapon = { id = "B", fire = fire, melee = true } }) end)()), { "equip" }, "melee flag change re-equips")
H.list_eq(types(P:events({ weapon = W("B"), dead = true })), { "death" }, "death")
H.list_eq(types(P:events({ weapon = W("B"), dead = false })), { "revive" }, "revive")
H.list_eq(types(P:events({ weapon = W("B"), loading = true })), { "level_change" }, "loading")
H.list_eq(types(P:events({ weapon = W("B"), loading = false })), { "level_entered" }, "loaded")
H.list_eq(types(P:events({ weapon_known = false })), {}, "a failed lookup says nothing")
H.list_eq(types(P:events({ weapon_known = false })), {}, "and again")
H.list_eq(types(P:events({})), {}, "one missed poll is ignored")
H.list_eq(types(P:events({})), { "unequip" }, "weapon gone for two polls")
H.list_eq(types(P:events({ weapon = { id = "C", disabled = true } })), { "equip" }, "disabled weapon")

local d1, d2 = { PresentationEffect = 0 }, { PresentationEffect = 1 }
H.list_eq(types(P:events({ weapon_known = false, bars = { MedKit = d1 } })), { "lightbar_enter:MedKit" }, "light bar enter")
H.list_eq(types(P:events({ weapon_known = false, bars = { MedKit = d1 } })), {}, "steady")
H.list_eq(types(P:events({ weapon_known = false, bars = { MedKit = d1, NRayScanner = d2 } })), { "lightbar_enter:NRayScanner" }, "second state")
H.list_eq(types(P:events({ weapon_known = false, bars = { NRayScanner = d2 } })), { "lightbar_leave:MedKit" }, "one leaves")
H.list_eq(types(P:events({ weapon_known = false, bars = {} })), { "lightbar_leave:NRayScanner" }, "all leave")
H.list_eq(types(P:events({ weapon_known = false })), {}, "bars unreadable: no leave")
H.list_eq(types(P:events({ weapon_known = false, default = { 1, 2, 3 } })), { "lightbar_default" }, "default colour")
H.list_eq(types(P:events({ weapon_known = false, default = { 1, 2, 3 } })), {}, "default steady")

-- a firing description change re-equips; the same one does not
do
  local Q = poller.new()
  local function WF(f) local w = W("A"); w.feel = f; return w end
  H.list_eq(types(Q:events({ weapon = WF({ mode = "automatic", interval = 100, count = 0, charge = 0 }) })), { "equip" }, "equip with feel")
  H.list_eq(types(Q:events({ weapon = WF({ mode = "automatic", interval = 100, count = 0, charge = 0 }) })), {}, "same feel")
  local evs = Q:events({ weapon = WF({ mode = "automatic", interval = 80, count = 0, charge = 0 }) })
  H.list_eq(types(evs), { "equip" }, "feel change re-equips")
  H.eq(evs[1].feel.interval, 80, "the event carries the feel")
end
-- every hold that starts or ends has a log line naming it; other events have none (T37)
do
  local d = poller.describe_hold
  H.eq(d({ type = "reload_start" }), "hold starts: reload", "reload starts")
  H.eq(d({ type = "reload_end" }), "hold ends: reload", "reload ends")
  H.eq(d({ type = "empty_start" }), "hold starts: empty", "empty")
  H.eq(d({ type = "rechamber_end" }), "hold ends: rechamber", "rechamber")
  H.eq(select(2, d({ type = "rechamber_start" })), "debug", "a rechamber comes with every shot: debug")
  H.eq(select(2, d({ type = "reload_start" })), "info", "the other holds: info")
  H.eq(d({ type = "pause" }), "hold starts: pause", "pause")
  H.eq(d({ type = "unpause" }), "hold ends: pause", "unpause")
  H.eq(d({ type = "holster" }), "hold starts: holster", "holster")
  H.eq(d({ type = "unholster" }), "hold ends: holster", "unholster")
  H.eq(d({ type = "block_start" }), "hold starts: block", "block")
  H.eq(d({ type = "death" }), "hold starts: dead", "death")
  H.eq(d({ type = "level_entered" }), "hold ends: loading", "level")
  H.eq(d({ type = "equip" }), nil, "equip is not a hold")
  H.eq(d({ type = "lightbar_enter", name = "x" }), nil, "nor a light bar state")
end
H.done("poller")
