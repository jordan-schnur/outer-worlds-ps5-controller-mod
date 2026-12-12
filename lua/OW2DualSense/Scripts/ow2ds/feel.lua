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

-- The per-weapon table, ow2ds_feel.lua beside config.lua, written by tools/trigger-feel.py from the
-- player's own weapon stats: { format = 1, weapons = { ["table:string"] = { mode, interval, count,
-- charge, amp, freq, kick_ms, strength, start, ["end"] } } }, keyed like datatables.loc_key.
M.FORMAT = 1
local MODE_TOKENS = {}
for _, v in pairs(TOKENS) do MODE_TOKENS[v] = true end
-- Each number's range: what the DLL's parser accepts (docs/architecture.md, triggerfeel).
local RANGES = { interval = 10000, count = 20, charge = 30000, amp = 8, freq = 255, kick_ms = 100, strength = 8, start = 9, ["end"] = 9 }
local TUNED = { "amp", "freq", "kick_ms", "strength", "start", "end" }

-- A whole number that prints without a decimal point (3.0 would print as "3.0", which the DLL rejects).
local function isint(v) return math.type(v) == "integer" end

-- Returns a list of error strings naming the field at fault; empty when valid.
function M.validate(t)
  if type(t) ~= "table" then return { "the file must return a table" } end
  local errs = {}
  if t.format ~= M.FORMAT then errs[#errs + 1] = ("format: must be %d, got %s"):format(M.FORMAT, tostring(t.format)) end
  if type(t.weapons) ~= "table" then errs[#errs + 1] = "weapons: must be a table"; return errs end
  for k, e in pairs(t.weapons) do
    local path = ("weapons[%s]"):format(tostring(k))
    if type(k) ~= "string" or not k:match("^%d+:%d+$") then errs[#errs + 1] = path .. ": the key must be \"table:string\""
    elseif type(e) ~= "table" then errs[#errs + 1] = path .. ": must be a table"
    else
      if not MODE_TOKENS[e.mode] then errs[#errs + 1] = path .. ".mode: not a firing shape: " .. tostring(e.mode) end
      for f, max in pairs(RANGES) do
        local v = e[f]
        if v ~= nil and not (isint(v) and v >= 0 and v <= max) then errs[#errs + 1] = ("%s.%s: must be an integer 0-%d, got %s"):format(path, f, max, tostring(v)) end
      end
    end
  end
  table.sort(errs)
  return errs
end

-- d (from describe) with the weapon's table entry: timing the live read left unknown is taken from
-- the table, and the per-weapon numbers are added. When the game has its own profile for this
-- weapon (game_profile), its break stands: strength and zones stay 0 (keep the base). Pure.
function M.apply(d, entry, game_profile)
  if type(d) ~= "table" then return nil end
  if type(entry) ~= "table" then return d end
  local out = {}
  for k, v in pairs(d) do out[k] = v end
  for _, f in ipairs{ "interval", "count", "charge" } do
    if (out[f] or 0) == 0 and isint(entry[f]) then out[f] = entry[f] end
  end
  for _, f in ipairs(TUNED) do out[f] = isint(entry[f]) and entry[f] or 0 end
  if game_profile then out.strength, out.start, out["end"] = 0, 0, 0 end
  out.tuned = true
  return out
end

-- Beam weapons (the spin beam family, the slow beam LMGs, the zyranium ray and the chainspark cannon)
-- are ordinary automatic fire modes in the game's data: their ShotTime is the damage tick, not a round
-- the player should feel (0.16 s for the spin beam, 0.075 s for the slow beam). docs/trigger-feel.md has
-- no separate continuous shape; an automatic whose interval is under 100 ms already plays one continuous
-- buzz (kAutoPulseMinIntervalMs), so a beam is described with a 50 ms interval. The class names are
-- from the weapon stats: Class_SPCL/Spinbeam and Class_LMG/LMG_Slowbeam.
M.BEAM_INTERVAL_MS = 50
local BEAM_NAMES = { "Spinbeam", "Slowbeam" }
function M.is_beam(weapon_id)
  if type(weapon_id) ~= "string" then return false end
  for _, n in ipairs(BEAM_NAMES) do
    if weapon_id:find(n, 1, true) then return true end
  end
  return false
end

-- d (from describe or apply) as a continuous buzz for a beam weapon; d itself otherwise. Pure.
function M.beam(d, weapon_id)
  if type(d) ~= "table" or d.mode ~= "automatic" or not M.is_beam(weapon_id) then return d end
  local out = {}
  for k, v in pairs(d) do out[k] = v end
  out.interval = M.BEAM_INTERVAL_MS
  return out
end

-- Returns nil only for a bad side.
function M.line(side, d)
  if not SIDES[side] then return nil end
  if type(d) ~= "table" or not d.mode then return "triggerfeel " .. side .. " off" end
  local line = ("triggerfeel %s %s %d %d %d"):format(side, d.mode, d.interval, d.count, d.charge)
  if d.tuned then
    for _, f in ipairs(TUNED) do line = line .. " " .. tostring(d[f]) end
  end
  return line
end

return M
