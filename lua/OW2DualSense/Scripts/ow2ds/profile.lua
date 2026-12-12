-- Turns the game's FAdaptiveTriggerProfile (already copied into a plain Lua table) into one
-- protocol line. Fields and ranges: D11AdaptiveTriggers.hpp and the extracted asset. Pure: no UE4SS calls.
local modes = require("ow2ds.modes")

local M = {}

local SIDES = { left = true, right = true, both = true }

-- Returns an integer clamped into [lo, hi], or nil when v is not a usable number.
local function num(v, lo, hi)
  if type(v) ~= "number" or v ~= v then return nil end
  v = math.floor(v + 0.5)
  if v < lo then return lo end
  if v > hi then return hi end
  return v
end

local function raw(v)
  if type(v) ~= "number" or v ~= v then return nil end
  return v
end

-- MultiPosFBStrengths and MultiPosVibeAmplitudes are fixed arrays of ten FClampedMultiPositionValue
-- (the extracted asset has indices 0 to 9, each { Value = n }): one value per zone, in order. A list
-- of ten numbers is expected, each either a number or { Value = n }; anything else is no effect.
-- (How UE4SS would expose such a fixed-size array property in game is unknown, and not guessed here.)
local function zones(v, hi)
  if type(v) ~= "table" then return nil end
  local out = {}
  for i = 1, 10 do
    local e = v[i]
    if type(e) == "table" then e = e.Value end
    out[i] = num(e, 0, hi)
    if out[i] == nil then return nil end
  end
  return out
end

local builders = {}

function builders.Feedback(p)
  local pos, str = num(p.FeedbackPosition, 0, 9), num(p.FeedbackStrength, 0, 8)
  if not (pos and str) then return nil end
  return ("feedback %d %d"):format(pos, str)
end

function builders.Weapon(p)
  local s0, e0 = raw(p.WeaponStartPos), raw(p.WeaponEndPos)
  local str = num(p.WeaponStrength, 0, 8)
  -- An end at or before the start describes no click; clamping would invent one.
  if not (s0 and e0 and str) or e0 <= s0 then return nil end
  local s = num(s0, 2, 7)
  local e = num(e0, s + 1, 8)
  return ("weapon %d %d %d"):format(s, e, str)
end

function builders.Vibration(p)
  local pos, amp, freq = num(p.VibrationPosition, 0, 9), num(p.VibrationAmplitude, 0, 8), num(p.VibrationFrequency, 0, 255)
  if not (pos and amp and freq) then return nil end
  return ("vibration %d %d %d"):format(pos, amp, freq)
end

function builders.SlopeFeedback(p)
  local s0, e0 = raw(p.SlopeStartPos), raw(p.SlopeEndPos)
  local ss, es = num(p.SlopeStartStrength, 1, 8), num(p.SlopeEndStrength, 1, 8)
  if not (s0 and e0 and ss and es) or e0 <= s0 then return nil end
  local s = num(s0, 0, 8)
  local e = num(e0, s + 1, 9)
  return ("slope %d %d %d %d"):format(s, e, ss, es)
end

function builders.MultiPositionFeedback(p)
  local z = zones(p.MultiPosFBStrengths, 8)
  if not z then return nil end
  return "multifeedback " .. table.concat(z, " ")
end

function builders.MultiPositionVibration(p)
  local z = zones(p.MultiPosVibeAmplitudes, 8)
  local f = num(p.MultiPosVibeFrequency, 0, 255)
  if not (z and f) then return nil end
  return ("multivibration %d %s"):format(f, table.concat(z, " "))
end

-- Returns nil only for a bad side; every other failure is "trigger <side> off".
function M.to_line(side, p)
  if not SIDES[side] then return nil end
  local off = "trigger " .. side .. " off"
  if type(p) ~= "table" then return off end
  local build = builders[modes.profile_type.name(p.ProfileType)]
  if not build then return off end
  local body = build(p)
  return body and ("trigger " .. side .. " " .. body) or off
end

-- The game's Priority field; unused by the line, kept so a caller can tell two profiles apart.
function M.priority(p) return type(p) == "table" and raw(p.Priority) or nil end

return M
