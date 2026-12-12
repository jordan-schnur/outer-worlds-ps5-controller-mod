-- Which weapons are worth following through their rechamber (docs/lua-mod.md, "Rechamber"). Pure.
-- The poll is 250 ms, so a cycle is only seen late and lost late: the release would trail the shot by
-- about a poll and the click would return about a poll after the weapon was ready. Below the floor
-- that lag is the whole cycle, and a cycle shorter than the poll can flicker the trigger, so those
-- weapons are left alone.
local M = {}

-- Seconds. The stats' cycle times: 0.82 (tactical rifle), 1.1, 1.8 are followed; 0.5 (pump shotguns)
-- and 0.066 (Versatile pistol) are not. Ours: three polls, so the release is felt for most of the cycle.
M.MIN_SECONDS = 0.75

local function secs(v) return type(v) == "number" and v == v and v > 0 and v or nil end

-- info: { requires = bRequiresReChamberOnFire, time = ReChamberTime, ads_alt = bUseAlternateADSRechamberTime, ads_time = ADSRechamberTime }
function M.engage(info, min_seconds)
  if type(info) ~= "table" or info.requires ~= true then return false end
  local t = secs(info.time)
  if not t then return false end
  if info.ads_alt == true and secs(info.ads_time) then t = math.min(t, info.ads_time) end
  return t >= (min_seconds or M.MIN_SECONDS)
end

return M
