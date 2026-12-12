-- Built-in trigger effects used when the game's own profile cannot be read.
-- The values are a taste call, not copied from the game; they only need to feel
-- distinct per mode. Each is a profile table so it passes through profile.to_line
-- and inherits its range checks.
local profile = require("ow2ds.profile")

local M = {}

-- Order from the recon's listing; unverified, kept here only.
M.MODE_ORDER = { "Disabled", "Automatic", "SemiAutomatic", "Burst", "Charge", "BurstCharge", "Melee", "Custom" }
M.MODE_NUMBERS = {}
for i, name in ipairs(M.MODE_ORDER) do M.MODE_NUMBERS[name] = i - 1 end

local function mode_name(m)
  if type(m) == "number" then return M.MODE_ORDER[m + 1] end
  if type(m) == "string" then
    local name = m:match("([^:]+)$")
    if M.MODE_NUMBERS[name] then return name end
  end
  return nil
end

local function P(t) t.bEnableTriggers = true; return t end

local fire = {
  Automatic = P{ AdaptiveTriggerProfile = "Vibration", VibrationPosition = 3, VibrationAmplitude = 5, VibrationFrequency = 40 },
  SemiAutomatic = P{ AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 },
  Burst = P{ AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 3, WeaponEndPos = 5, WeaponStrength = 4 },
  Charge = P{ AdaptiveTriggerProfile = "SlopeFeedback", SlopeStartPos = 1, SlopeEndPos = 8, SlopeStartStrength = 1, SlopeEndStrength = 7 },
  BurstCharge = P{ AdaptiveTriggerProfile = "MultiPositionFeedback", MultiPosFBStrengths = { 0, 0, 2, 3, 4, 5, 6, 6, 6, 6 } },
  Melee = P{ AdaptiveTriggerProfile = "Feedback", FeedbackPosition = 5, FeedbackStrength = 3 },
  Custom = P{ AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 5 },
}

-- Aim (left) trigger: a light resistance wall for every firearm mode, none for melee.
local aim = P{ AdaptiveTriggerProfile = "Feedback", FeedbackPosition = 3, FeedbackStrength = 2 }

-- Returns a profile table, or nil for "release this trigger".
function M.profile(mode, side)
  local name = mode_name(mode)
  if not name or name == "Disabled" then return nil end
  if side == "right" then return fire[name] end
  if side == "left" and name ~= "Melee" then return aim end
  return nil
end

function M.line(mode, side)
  return profile.to_line(side, M.profile(mode, side))
end

return M
