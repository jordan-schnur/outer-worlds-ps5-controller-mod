-- The `triggerfeel` line: how the equipped weapon fires, for the DLL's trigger program
-- (docs/trigger-feel.md). Built from the fire mode's members (game.lua reads them). Pure.
local M = {}

-- EAdaptiveTriggerMode names (modes.lua) to the line's mode tokens. Disabled and Custom have none.
local TOKENS = { SemiAutomatic = "semiautomatic", Automatic = "automatic", Burst = "burst", Charge = "charge", BurstCharge = "burstcharge", Melee = "melee" }
local SIDES = { left = true, right = true, both = true }

-- Seconds (the fire mode's float members) to whole milliseconds. That they are seconds is a
-- reading of the names, unverified; anything outside (0, 5] s is treated as unknown (0).
function M.ms(seconds)
  if type(seconds) ~= "number" or seconds ~= seconds or seconds <= 0 or seconds > 5 then return 0 end
  return math.floor(seconds * 1000 + 0.5)
end

local function count(v)
  if type(v) ~= "number" or v ~= v or v < 1 or v > 20 then return 0 end
  return math.floor(v)
end

-- mode_name: an EAdaptiveTriggerMode name; fm: { ShotTime, ShotsPerBurst, BurstDuration,
-- ChargeDuration }, any of them nil. Returns { mode, interval, count, charge } or nil.
function M.describe(mode_name, fm)
  local token = TOKENS[mode_name]
  if not token then return nil end
  fm = type(fm) == "table" and fm or {}
  local d = { mode = token, interval = M.ms(fm.ShotTime), count = 0, charge = 0 }
  if mode_name == "Burst" or mode_name == "BurstCharge" then
    d.count = count(fm.ShotsPerBurst)
    -- BurstShotTimes (a TArray) is not read; the burst's even spacing stands in for it.
    local per = (d.count > 0 and type(fm.BurstDuration) == "number") and M.ms(fm.BurstDuration / d.count) or 0
    if per > 0 then d.interval = per end
  end
  if mode_name == "Charge" or mode_name == "BurstCharge" then
    local c = type(fm.ChargeDuration) == "number" and fm.ChargeDuration or 0
    d.charge = (c > 0 and c <= 30) and math.floor(c * 1000 + 0.5) or 0
  end
  return d
end

-- Returns nil only for a bad side.
function M.line(side, d)
  if not SIDES[side] then return nil end
  if type(d) ~= "table" or not d.mode then return "triggerfeel " .. side .. " off" end
  return ("triggerfeel %s %s %d %d %d"):format(side, d.mode, d.interval, d.count, d.charge)
end

return M
