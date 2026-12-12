-- Replays a recorded signal trace (ow2ds_trace_<n>.txt, docs/lua-mod.md "Recording a session")
-- through the mod's own decision code: the pause decision (game.pause_decision), the rechamber
-- hold, the poisoning and med kit signals (signals.lua), then the poller and the state machine. It
-- prints what would have been sent, so logic can be checked against a recording on the Mac.
--
--   cd lua && lua tests/replay.lua <trace> [--cinematic] [--data <ow2ds_data.lua>]
--
-- A recording is game data: keep it out of the repository. The weapon is a stand-in (any recorded
-- weapon arms "weapon 4 6 6"), and without --data the light bar states are stand-in colours.
local dir = (debug.getinfo(1, "S").source:match("^@(.*)[/\\]") or ".")
package.path = dir .. "/../OW2DualSense/Scripts/?.lua;" .. package.path

local game = require("ow2ds.game")
local signals = require("ow2ds.signals")
local poller_mod = require("ow2ds.poller")
local state_mod = require("ow2ds.state")
local datafile = require("ow2ds.datafile")

local M = {}

local STAND_IN_FIRE = { ProfileType = 4, WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 }
local STAND_IN_BARS = {
  ZyraniumPoisoning = { PresentationEffect = 0, BaseColour = { R = 120, G = 126, B = 57 } },
  MedKit = { PresentationEffect = 0, BaseColour = { R = 0, G = 255, B = 0 } },
}

local function split(line)
  local t = {}
  for field in (line .. "\t"):gmatch("([^\t]*)\t") do t[#t + 1] = field end
  return t
end
local function bool(s) if s == "true" then return true elseif s == "false" then return false end return nil end
local function num(s) return tonumber(s) end

-- opts: cinematic (count the cutscene flag, as pause_cinematic), bars (light bar state data by name)
function M.run(text, opts)
  opts = opts or {}
  local bars_data = opts.bars or STAND_IN_BARS
  local out = { ("replay: stand-in weapon (weapon 4 6 6) and %s; cinematic %s"):format(
    opts.bars and "light bar states from the data file" or "stand-in light bar colours", opts.cinematic and "counted" or "ignored") }
  local poller, state = poller_mod.new(), state_mod.new()
  local poison, medkit = signals.new_poison(), signals.new_medkit()
  local values = {}            -- member -> recorded text, for the pause flags
  local weapon, paused, rechambering, poison_on = nil, nil, nil, false
  local function emit(wall, s) out[#out + 1] = wall .. " " .. s end

  local function step(wall, t)
    local snap = { weapon_known = true, weapon = weapon and { id = weapon, fire = STAND_IN_FIRE } or nil,
      paused = paused, rechambering = rechambering, bars = {} }
    if poison_on and bars_data.ZyraniumPoisoning then snap.bars.ZyraniumPoisoning = bars_data.ZyraniumPoisoning end
    if medkit:observe(t, nil) and bars_data.MedKit then snap.bars.MedKit = bars_data.MedKit end
    for _, ev in ipairs(poller:events(snap)) do
      local hold = poller_mod.describe_hold(ev)
      if hold then emit(wall, hold)
      elseif ev.type == "lightbar_enter" then emit(wall, "light bar state enters: " .. ev.name)
      elseif ev.type == "lightbar_leave" then emit(wall, "light bar state leaves: " .. ev.name) end
      for _, line in ipairs(state:handle(ev)) do emit(wall, "send " .. line) end
    end
  end

  local last_wall, last_t = nil, 0
  for line in text:gmatch("[^\r\n]+") do
    if line:sub(1, 1) ~= "#" then
      local f = split(line)
      local wall, t, kind = f[1], tonumber(f[2]) or last_t, f[3]
      last_wall, last_t = wall, t
      if kind == "MARK" then emit(wall, "MARK " .. tostring(f[4]))
      elseif kind == "WOULD" then emit(wall, "recorded: " .. tostring(f[5]))
      elseif kind == "DROPPED" or kind == "STOP" then emit(wall, "trace " .. kind .. ": " .. table.concat(f, " ", 4))
      elseif kind == "V" then
        local id, member, new = f[4], f[5], f[7]
        if id == "weapon.id" then
          weapon = (new ~= nil and new ~= "" and not new:find("^nil")) and new or nil
        elseif id == "player.pawn" and (new == nil or new:find("^nil")) then
          -- No player: live sets paused false at once.
          paused, values = false, {}
        elseif (id == "pause.fpvmesh" or id == "pause.fpvanim") and (new == nil or new:find("^nil")) then
          -- The flags cannot be read: live lets the pause go after a few polls; here at once.
          values = {}
          paused = false
        elseif id and id:find("^pause%.") then
          values[member] = bool(new)
          local known, any = game.pause_decision(values, opts.cinematic)
          if known then paused = any end
        elseif id == "rechamber.state" then
          local b = bool(new)
          if b ~= nil then rechambering = b end
        elseif id == "lightbar.rad" then
          poison_on = poison:observe(num(new))
        elseif id == "lightbar.toxicity" then
          medkit:observe(t, num(new))
        end
        step(wall, t)
      end
    end
  end
  -- Let a med kit hold that is still showing run out.
  if last_wall then step(last_wall .. " +" .. signals.MEDKIT_HOLD .. " s", last_t + signals.MEDKIT_HOLD) end
  return out
end

-- Returns the printed lines and an exit code.
function M.main(args)
  local path, opts = nil, {}
  local i = 1
  while i <= #args do
    local a = args[i]
    if a == "--cinematic" then opts.cinematic = true
    elseif a == "--data" then
      i = i + 1
      local tbl, err = datafile.read(args[i])
      if not tbl then return { "replay: cannot read " .. tostring(args[i]) .. ": " .. tostring(err) }, 1 end
      local d = datafile.to_data(tbl)
      opts.bars = d.lightbar and d.lightbar.states or {}
    else path = a end
    i = i + 1
  end
  if not path then return { "usage: lua tests/replay.lua <ow2ds_trace_N.txt> [--cinematic] [--data <ow2ds_data.lua>]" }, 2 end
  local f, err = io.open(path, "r")
  if not f then return { "replay: cannot open " .. path .. ": " .. tostring(err) }, 1 end
  local text = f:read("a")
  f:close()
  return M.run(text, opts), 0
end

-- Run as a script (not when required by a test).
if arg and arg[0] and (arg[0]:find("[/\\]replay%.lua$") or arg[0] == "replay.lua") then
  local lines, code = M.main(arg)
  for _, l in ipairs(lines) do print(l) end
  os.exit(code)
end

return M
