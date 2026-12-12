-- Turns the game's trigger profile struct (already copied into a plain Lua table
-- by the game layer) into one protocol line. Pure: no UE4SS calls.
local M = {}

-- The enum order is read from the recon's listing, not observed. The probe report
-- shows the real values; fix them here and nowhere else.
M.TYPE_ORDER = { "None", "Feedback", "Weapon", "Vibration", "SlopeFeedback", "MultiPositionFeedback", "MultiPositionVibration" }
M.TYPE_NUMBERS = {}
for i, name in ipairs(M.TYPE_ORDER) do M.TYPE_NUMBERS[name] = i - 1 end

local SIDES = { left = true, right = true, both = true }

function M.type_name(t)
  if type(t) == "number" then return M.TYPE_ORDER[t + 1] end
  if type(t) == "string" then
    -- UE4SS may stringify an enum as "EnumName::Value".
    local name = t:match("([^:]+)$")
    if M.TYPE_NUMBERS[name] then return name end
  end
  return nil
end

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

local function zones(arr, hi)
  if type(arr) ~= "table" or #arr == 0 then return nil end
  local out = {}
  for i = 1, 10 do
    -- Short arrays are padded with 0 (no effect in that zone) rather than rejected.
    out[i] = num(arr[i] or 0, 0, hi)
    if not out[i] then return nil end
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
  if type(p) ~= "table" or p.bEnableTriggers == false then return off end
  local build = builders[M.type_name(p.AdaptiveTriggerProfile)]
  if not build then return off end
  local body = build(p)
  return body and ("trigger " .. side .. " " .. body) or off
end

return M
