package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local give_mod = require("ow2ds.give")
local log = require("ow2ds.log")

local printed = {}
local L = log.new{ print = function(m) printed[#printed + 1] = m end, level = "debug" }
local function count_logged(s) local n = 0; for _, m in ipairs(printed) do if m:find(s, 1, true) then n = n + 1 end end return n end

local TACTICAL = "/Game/Blueprints/WEAP/Class_MR/Tactical/Base/Weapon_MR_Tactical_BASE.Weapon_MR_Tactical_BASE_C"

-- A fake game facade and a fake thread hop. `deferred` holds work posted to the game thread.
local function rig(over)
  over = over or {}
  local r = { calls = {}, deferred = {}, ready = true, pc = {}, pawn_status = "ok" }
  for k, v in pairs(over) do r[k] = v end
  local game = {
    controller = function() if r.pc then return r.pc, "pc" end end,
    read = function(_, _, name) if name == "Pawn" then if r.pawn_status == "ok" then return {}, "ok" end return nil, r.pawn_status end end,
    give = function(path, count)
      r.calls[#r.calls + 1] = { path, count }
      if r.give_raises then error("boom") end
      if r.give_result == false then return false, "class not loaded" end
      return true
    end,
  }
  printed = {}
  r.give = give_mod.new{
    game = game, log = L,
    ready = function() return r.ready end,
    on_game_thread = (not r.no_thread) and function(f) r.deferred[#r.deferred + 1] = f; return true end or nil,
  }
  function r.run(params) local reply = r.give:handle(params); for _, f in ipairs(r.deferred) do f() end; r.deferred = {}; return reply end
  return r
end

-- the short names the IC asked for exist and point at the confirmed paths
H.eq(give_mod.ITEMS.tactical_rifle.path, TACTICAL, "tactical rifle path")
for _, n in ipairs{ "tactical_rifle", "sniper", "shotgun", "smg", "charge", "inhaler" } do
  local it = give_mod.ITEMS[n]
  H.truthy(it and it.path:find("^/Game/") and it.path:find("_C$"), "item " .. n .. " has a class path")
end

-- 1. a valid give: nothing happens until the game thread runs it
do
  local r = rig()
  local reply = r.give:handle({ "tactical_rifle" })
  H.eq(#r.calls, 0, "no call before the game thread runs it")
  H.eq(#r.deferred, 1, "work is posted to the game thread")
  H.truthy(reply:find("queued", 1, true), "reply says queued")
  r.deferred[1]()
  H.eq(#r.calls, 1, "one call"); H.eq(r.calls[1][1], TACTICAL, "path"); H.eq(r.calls[1][2], 1, "default count 1")
  H.eq(count_logged("give: tactical_rifle x1: ok"), 1, "one log line per give")
end

-- 2. count, case, full path
do
  local r = rig(); r.run({ "TACTICAL_RIFLE", "3" })
  H.eq(r.calls[1] and r.calls[1][2], 3, "count 3; names are case-insensitive")
  r = rig(); r.run({ TACTICAL })
  H.eq(r.calls[1] and r.calls[1][1], TACTICAL, "an allowlisted full path is accepted")
  r = rig(); r.run({ "/Game/Blueprints/Other/Thing.Thing_C" })
  H.eq(#r.calls, 0, "a path that is not in the list is refused")
  for _, bad in ipairs{ "0", "-1", "abc", "2.5", "100", "1e2", "" } do
    r = rig(); local reply = r.run({ "sniper", bad })
    H.eq(#r.calls, 0, "count '" .. bad .. "' refused"); H.truthy(reply:find("count", 1, true), "reply names the count problem for '" .. bad .. "'")
  end
  r = rig(); r.run({ "ow2ds_give", "sniper" })
  H.eq(r.calls[1] and r.calls[1][1], give_mod.ITEMS.sniper.path, "the command word itself is tolerated as params[1]")
end

-- 3. unknown names and list
do
  local r = rig(); local reply = r.run({ "plasma_cannon" })
  H.eq(#r.calls, 0, "unknown name refused"); H.truthy(reply:find("unknown", 1, true) and reply:find("tactical_rifle", 1, true), "reply lists the known names")
  r = rig(); reply = r.run({})
  H.eq(#r.calls, 0, "no arguments: no call"); H.truthy(reply:find("usage", 1, true), "usage shown")
  r = rig(); reply = r.run({ "list" })
  H.eq(#r.calls, 0, "list gives nothing"); H.truthy(reply:find("inhaler", 1, true), "list names the inhaler")
end

-- 4. world not ready, no player, no thread
do
  local r = rig{ ready = false }; r.run({ "sniper" })
  H.eq(#r.calls, 0, "not ready: refused"); H.eq(count_logged("refused"), 1, "refusal logged once")
  r = rig{ pc = false }; r.run({ "sniper" }); H.eq(#r.calls, 0, "no player controller: refused")
  r = rig{ pawn_status = "null" }; r.run({ "sniper" }); H.eq(#r.calls, 0, "no pawn: refused")
  r = rig{ no_thread = true }; local reply = r.run({ "sniper" })
  H.eq(#r.calls, 0, "no game-thread hop available: refused"); H.truthy(reply:find("thread", 1, true), "reply says why")
end

-- 5. readiness is checked when the work runs, not only when it is queued
do
  local r = rig(); r.give:handle({ "sniper" }); r.ready = false; r.deferred[1]()
  H.eq(#r.calls, 0, "world became unready between queue and run: refused")
end

-- 6. failure and error are logged, not raised
do
  local r = rig{ give_result = false }; r.run({ "sniper" })
  H.eq(#r.calls, 1, "attempted"); H.eq(count_logged("give: sniper x1: failed (class not loaded)"), 1, "failure logged with the reason")
  r = rig{ give_raises = true }; local ok = pcall(r.run, { "sniper" })
  H.truthy(ok, "an error in the call does not escape"); H.eq(count_logged("give: sniper"), 1, "error logged once")
end

H.done("give")
