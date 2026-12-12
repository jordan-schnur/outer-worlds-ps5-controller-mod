-- Decides which protocol lines to send. Mirrors the game's own trigger subsystem:
-- triggers are released for any of its pause reasons and restored after. Pure.
local profile = require("ow2ds.profile")
local fallback = require("ow2ds.fallback")
local lightbar = require("ow2ds.lightbar")

local M = {}
local State = {}
State.__index = State

-- What the DLL holds after connect or `reset`, so these are never worth sending.
local BASELINE = { left = "trigger left off", right = "trigger right off", lightbar = "lightbar reset" }
local TARGETS = { "left", "right", "lightbar" }

-- Pause reasons beyond "holstered" (no weapon), named after the game's EPausedTriggerReason.
local HOLD_EVENTS = {
  pause = { "paused", true }, unpause = { "paused", false },
  reload_start = { "reload", true }, reload_end = { "reload", false },
  death = { "dead", true }, revive = { "dead", false },
  level_change = { "level", true }, level_entered = { "level", false },
}

function M.new(opts)
  opts = opts or {}
  local self = setmetatable({}, State)
  self.opts = opts
  self.holds = {}
  self.weapon = nil
  self.bars = {}      -- active light bar states, oldest first
  self.low_health = false
  self.sent = {}
  for k, v in pairs(BASELINE) do self.sent[k] = v end
  return self
end

function State:_held()
  local h = self.holds
  return h.paused or h.reload or h.dead or h.level or self.weapon == nil
end

function State:_trigger_line(side)
  local off = "trigger " .. side .. " off"
  local w = self.weapon
  if self:_held() or not w then return off end
  local p = side == "right" and w.fire or w.aim
  if p then return profile.to_line(side, p) end
  -- A profile read for one trigger and absent for the other is the game's answer for that
  -- trigger; invent an effect only when nothing could be read at all.
  if w.fire or w.aim then return "trigger " .. side .. " off" end
  return fallback.line(w.mode, side)
end

function State:_lightbar_line()
  local top = self.bars[#self.bars]
  if top then return lightbar.to_line(top.data, { colour = top.colour, srgb = self.opts.srgb }) end
  if self.low_health then return "lightbar cycle 255 0 0 40 0 0 1" end
  local d = self.opts.default_lightbar
  if d then return ("lightbar solid %d %d %d"):format(d[1], d[2], d[3]) end
  return BASELINE.lightbar
end

function State:_desired()
  return { left = self:_trigger_line("left"), right = self:_trigger_line("right"), lightbar = self:_lightbar_line() }
end

function State:_diff()
  local want, out = self:_desired(), {}
  for _, t in ipairs(TARGETS) do
    if want[t] ~= self.sent[t] then
      self.sent[t] = want[t]
      out[#out + 1] = want[t]
    end
  end
  return out
end

local function remove_bar(bars, name)
  for i, b in ipairs(bars) do
    if b.name == name then table.remove(bars, i); return true end
  end
  return false
end

function State:handle(ev)
  if type(ev) ~= "table" then return {} end
  local t = ev.type
  local hold = HOLD_EVENTS[t]
  if hold then
    self.holds[hold[1]] = hold[2]
  elseif t == "equip" then
    self.weapon = { fire = ev.fire, aim = ev.aim, mode = ev.mode }
  elseif t == "unequip" then
    self.weapon = nil
  elseif t == "lightbar_enter" then
    if type(ev.data) ~= "table" then return {} end
    remove_bar(self.bars, ev.name)
    self.bars[#self.bars + 1] = { name = ev.name, data = ev.data, colour = ev.colour }
  elseif t == "lightbar_leave" then
    remove_bar(self.bars, ev.name)
  elseif t == "health" then
    local th = self.opts.low_health
    if th and type(ev.fraction) == "number" then self.low_health = ev.fraction < th end
  else
    return {}
  end
  return self:_diff()
end

-- After a reconnect the DLL is in its reset state, so only differences from that need sending.
function State:replay()
  for k, v in pairs(BASELINE) do self.sent[k] = v end
  return self:_diff()
end

return M
