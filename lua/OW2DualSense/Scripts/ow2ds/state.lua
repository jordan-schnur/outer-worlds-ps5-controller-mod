-- Decides which protocol lines to send. Mirrors the game's own trigger subsystem: triggers are
-- released for its pause reasons (EPausedTriggerReason: Initialisation, LevelTransition, GamePaused,
-- Holster, Reload, Death) and restored after. Pure.
local profile = require("ow2ds.profile")
local lightbar = require("ow2ds.lightbar")
local feel = require("ow2ds.feel")

local M = {}
local State = {}
State.__index = State

-- What the DLL holds after connect or `reset`, so these are never worth sending. The resting
-- colour has no baseline: a restarted DLL has forgotten it.
local BASELINE = { left = "trigger left off", right = "trigger right off", lightbar = "lightbar reset", resting = "",
  feel = "triggerfeel right off", haptics = "haptics resume" }
-- Resting before the light bar, so a reset that follows already shows the new colour.
local TARGETS = { "left", "right", "resting", "lightbar", "feel", "haptics" }

local HOLD_EVENTS = {
  pause = { "paused", true }, unpause = { "paused", false },
  reload_start = { "reload", true }, reload_end = { "reload", false },
  holster = { "holster", true }, unholster = { "holster", false },
  death = { "dead", true }, revive = { "dead", false },
  level_change = { "level", true }, level_entered = { "level", false },
  -- An empty magazine releases only the fire trigger (design guide rule 2); the aim trigger stays.
  empty_start = { "empty", true }, empty_end = { "empty", false },
  -- A weapon cycling its action after each shot cannot fire, so its fire trigger goes slack until it is
  -- ready, the same cue as an empty magazine (design guide T2; docs/lua-mod.md, "Rechamber").
  rechamber_start = { "rechamber", true }, rechamber_end = { "rechamber", false },
  block_start = { "block", true }, block_end = { "block", false },
}

-- When light bar states overlap, the higher one shows. The order is the design guide's section 4c
-- (poisoning, proximity, med kit, time dilation, then the gadgets), not the game's. The med kit is
-- above time dilation because it is brief and would never show otherwise; the guide's order of the
-- two gadgets (shield above N-ray) is not followed here: it has never been played either way.
local BAR_PRIORITY = { ZyraniumPoisoning = 7, ZyraniumProximity = 6, MedKit = 5, TacticleTimeDilation = 4, NRayScanner = 3, ShieldProjector = 2 }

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

-- Light resistance on the left trigger while blocking with a melee weapon (optional, off by default:
-- the guide says to keep the left trigger light, T10, and the IC has not asked for it). Feedback from
-- zone 2 at strength 2 of 8, the strength the guide gives melee (T9: community mods use 2 to 3).
local BLOCK_LINE = "trigger left feedback 2 2"

function State:_trigger_line(side)
  local off = "trigger " .. side .. " off"
  local w = self.weapon
  if self:_held() or not w or w.disabled then return off end
  if side == "left" and w.melee and self.holds.block and self.opts.block_feel then return BLOCK_LINE end
  if side == "right" and (self.holds.empty or self.holds.rechamber) then return off end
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
  return BASELINE.lightbar
end

-- The DLL shows the resting colour on `lightbar reset`, unless the player chose their own there
-- ([lightbar] resting = custom). config.lua's default_lightbar wins over the game's.
function State:_resting_line()
  local d = self.opts.default_lightbar or self.game_default
  if d then return ("lightbar resting %d %d %d"):format(d[1], d[2], d[3]) end
  return BASELINE.resting
end

-- A menu, conversation or cutscene: the audio-derived haptics have nothing to say there (design
-- guide H3). Only `paused` does this; a level load keeps its own hold.
function State:_haptics_line()
  return self.holds.paused and "haptics pause" or BASELINE.haptics
end

function State:_diff()
  local want = { left = self:_trigger_line("left"), right = self:_trigger_line("right"), resting = self:_resting_line(),
    lightbar = self:_lightbar_line(), feel = self:_feel_line(), haptics = self:_haptics_line() }
  -- Steady while paused: whatever is showing stays, and states that come and go meanwhile are
  -- applied together when play resumes (a bar that changes behind a menu reads as noise).
  if self.holds.paused then
    want.lightbar = self.shown_bar or BASELINE.lightbar
  else
    self.shown_bar = want.lightbar
  end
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
    self.weapon = { fire = ev.fire, aim = ev.aim, disabled = ev.disabled, feel = ev.feel, melee = ev.melee }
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
