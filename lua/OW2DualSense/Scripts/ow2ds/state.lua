-- Decides which protocol lines to send. Mirrors the game's own trigger subsystem: triggers are
-- released for its pause reasons (EPausedTriggerReason: Initialisation, LevelTransition, GamePaused,
-- Holster, Reload, Death) and restored after. Pure.
local profile = require("ow2ds.profile")
local lightbar = require("ow2ds.lightbar")
local feel = require("ow2ds.feel")

local M = {}
local State = {}
State.__index = State

-- What the DLL holds after connect or `reset`, so these are never worth sending.
local BASELINE = { left = "trigger left off", right = "trigger right off", lightbar = "lightbar reset", feel = "triggerfeel right off" }
local TARGETS = { "left", "right", "lightbar", "feel" }

local HOLD_EVENTS = {
  pause = { "paused", true }, unpause = { "paused", false },
  reload_start = { "reload", true }, reload_end = { "reload", false },
  holster = { "holster", true }, unholster = { "holster", false },
  death = { "dead", true }, revive = { "dead", false },
  level_change = { "level", true }, level_entered = { "level", false },
  -- An empty magazine releases only the fire trigger (design guide rule 2); the aim trigger stays.
  empty_start = { "empty", true }, empty_end = { "empty", false },
}

-- When light bar states overlap, the higher one shows. The order is the design guide's
-- suggestion (poisoning, proximity, time dilation, gadgets, med kit), not the game's.
local BAR_PRIORITY = { ZyraniumPoisoning = 6, ZyraniumProximity = 5, TacticleTimeDilation = 4, NRayScanner = 3, ShieldProjector = 2, MedKit = 1 }

function M.new(opts)
  opts = opts or {}
  local self = setmetatable({}, State)
  self.opts = opts
  self.holds = {}
  self.weapon = nil
  self.bars = {}      -- name -> state data
  self.game_default = nil
  self.sent = {}
  for k, v in pairs(BASELINE) do self.sent[k] = v end
  return self
end

function State:_held()
  local h = self.holds
  return h.paused or h.reload or h.holster or h.dead or h.level or self.weapon == nil
end

function State:_trigger_line(side)
  local off = "trigger " .. side .. " off"
  local w = self.weapon
  if self:_held() or not w or w.disabled then return off end
  if side == "right" and self.holds.empty then return off end
  return profile.to_line(side, side == "right" and w.fire or w.aim)
end

-- How the weapon fires, for the DLL's trigger program. Not held back by reload, pause and the rest:
-- the right trigger's own Off already makes the DLL yield, so the line only changes with the weapon.
function State:_feel_line()
  local w = self.weapon
  if not w or w.disabled or not w.feel then return BASELINE.feel end
  return feel.line("right", w.feel)
end

function State:_lightbar_line()
  local best, best_p = nil, -1
  for name, data in pairs(self.bars) do
    local p = BAR_PRIORITY[name] or 0
    if p > best_p then best, best_p = data, p end
  end
  if best then return lightbar.to_line(best) end
  local d = self.opts.default_lightbar or self.game_default
  if d then return lightbar.solid(d) end
  return BASELINE.lightbar
end

function State:_diff()
  local want = { left = self:_trigger_line("left"), right = self:_trigger_line("right"), lightbar = self:_lightbar_line(), feel = self:_feel_line() }
  local out = {}
  for _, t in ipairs(TARGETS) do
    if want[t] ~= self.sent[t] then
      self.sent[t] = want[t]
      out[#out + 1] = want[t]
    end
  end
  return out
end

function State:handle(ev)
  if type(ev) ~= "table" then return {} end
  local t = ev.type
  local hold = HOLD_EVENTS[t]
  if hold then
    self.holds[hold[1]] = hold[2]
  elseif t == "equip" then
    self.weapon = { fire = ev.fire, aim = ev.aim, disabled = ev.disabled, feel = ev.feel }
  elseif t == "unequip" then
    self.weapon = nil
  elseif t == "lightbar_enter" then
    if type(ev.data) ~= "table" or type(ev.name) ~= "string" then return {} end
    self.bars[ev.name] = ev.data
  elseif t == "lightbar_leave" then
    self.bars[ev.name] = nil
  elseif t == "lightbar_default" then
    self.game_default = lightbar.rgb(ev.rgb and { R = ev.rgb[1], G = ev.rgb[2], B = ev.rgb[3] } or nil)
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
