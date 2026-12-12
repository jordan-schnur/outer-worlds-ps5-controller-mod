package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local poller = require("ow2ds.poller")

local function types(evs) local t = {}; for _, e in ipairs(evs) do t[#t + 1] = e.type .. (e.name and (":" .. e.name) or "") end; return t end
local semi = { AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 }

local P = poller.new()
H.list_eq(types(P:events({})), {}, "empty snapshot")
H.list_eq(types(P:events({ weapon = { id = "A", fire = semi } })), { "equip" }, "equip")
H.list_eq(types(P:events({ weapon = { id = "A", fire = semi } })), {}, "unchanged")
H.list_eq(types(P:events({ weapon = { id = "A", fire = { AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 3, WeaponEndPos = 6, WeaponStrength = 6 } } })), { "equip" }, "profile content change re-equips")
H.list_eq(types(P:events({ weapon = { id = "B", fire = semi } })), { "equip" }, "other weapon")
H.list_eq(types(P:events({ weapon = { id = "B", fire = semi }, reloading = true })), { "reload_start" }, "reload start")
H.list_eq(types(P:events({ weapon = { id = "B", fire = semi }, reloading = true })), {}, "reload steady")
H.list_eq(types(P:events({ weapon = { id = "B", fire = semi }, reloading = false })), { "reload_end" }, "reload end")
H.list_eq(types(P:events({ weapon = { id = "B", fire = semi }, reloading = nil })), {}, "unknown value keeps last")
H.list_eq(types(P:events({ paused = true, weapon = { id = "B", fire = semi } })), { "pause" }, "pause")
H.list_eq(types(P:events({ paused = false, weapon = { id = "B", fire = semi } })), { "unpause" }, "unpause")
H.list_eq(types(P:events({ dead = true, weapon = { id = "B", fire = semi } })), { "death" }, "death")
H.list_eq(types(P:events({ dead = false, weapon = { id = "B", fire = semi } })), { "revive" }, "revive")
H.list_eq(types(P:events({ loading = true, weapon = { id = "B", fire = semi } })), { "level_change" }, "loading")
H.list_eq(types(P:events({ loading = false, weapon = { id = "B", fire = semi } })), { "level_entered" }, "loaded")
H.list_eq(types(P:events({})), {}, "one missed poll is ignored")
H.list_eq(types(P:events({})), { "unequip" }, "weapon gone for two polls")
H.list_eq(types(P:events({ health = 0.5 })), { "health" }, "health")
H.list_eq(types(P:events({ health = 0.5 })), {}, "health steady")
local d = { PresentationEffect = "Solid" }
H.list_eq(types(P:events({ health = 0.5, lightbar = { name = "MedKit", data = d } })), { "lightbar_enter:MedKit" }, "lightbar enter")
H.list_eq(types(P:events({ health = 0.5, lightbar = { name = "MedKit", data = d } })), {}, "lightbar steady")
H.list_eq(types(P:events({ health = 0.5, lightbar = { name = "NRayScanner", data = d } })), { "lightbar_leave:MedKit", "lightbar_enter:NRayScanner" }, "lightbar swap")
H.list_eq(types(P:events({ health = 0.5 })), { "lightbar_leave:NRayScanner" }, "lightbar leave")
H.done("poller")
