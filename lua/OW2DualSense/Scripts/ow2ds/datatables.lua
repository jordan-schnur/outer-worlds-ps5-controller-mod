-- Plain-Lua form of the two data assets, and how a weapon picks its profiles. The game layer
-- reads each asset once into "raw" lists of { key, value } pairs and never touches the objects
-- again; everything here is pure.
local modes = require("ow2ds.modes")
local lightbar = require("ow2ds.lightbar")

local M = {}

-- LoadAsset wants "/Game/Dir/Name.Name". A soft pointer or an object can stringify as that, or as
-- "ClassName /Game/Dir/Name.Name"; returns the path part, or nil.
function M.asset_path(text)
  if type(text) ~= "string" then return nil end
  local p = text:match("^%S+%s+(/%S+)$") or text:match("^(/%S+)$")
  return p
end

-- FLocString (OEIText.hpp: StringTableID, StringID, StringTableName) as a table key. Only the two
-- numbers are used: at runtime StringTableName reads as "None" even when the ID is real, so the
-- name cannot be matched against anything.
function M.loc_key(loc)
  if type(loc) ~= "table" then return nil end
  local tid, sid = loc.StringTableID, loc.StringID
  if type(tid) ~= "number" or type(sid) ~= "number" then return nil end
  return ("%d:%d"):format(tid, sid)
end

local function profiles(v)
  if type(v) ~= "table" then return nil end
  return { main = v.MainFireProfile, alt = v.AlternativeFireProfile }
end

-- raw = { common = { {key=, value=}... }, custom = { {key=, value=}... } }
-- CommonWeaponTriggerProfiles keys are EAdaptiveTriggerMode values and may arrive as numbers.
function M.triggers(raw)
  local out = { common = {}, custom = {}, counts = { common = 0, custom = 0 } }
  if type(raw) ~= "table" then return out end
  for _, e in ipairs(raw.common or {}) do
    local name = modes.trigger_mode.name(e.key)
    local p = profiles(e.value)
    if name and p then out.common[name] = p; out.counts.common = out.counts.common + 1 end
  end
  for _, e in ipairs(raw.custom or {}) do
    local key = M.loc_key(e.key)
    local p = profiles(e.value)
    if key and p then out.custom[key] = p; out.counts.custom = out.counts.custom + 1 end
  end
  return out
end

-- Picks the profiles for a weapon: its name's entry in the custom table first, else the entry
-- for its mode in the common table. Returns { fire, aim, source } (fire = MainFireProfile for the
-- right trigger, aim = AlternativeFireProfile for the left), { disabled = true } for the Disabled
-- mode, or nil when the weapon matches nothing.
function M.select(data, mode_name, weapon_loc)
  if type(data) ~= "table" then return nil end
  local key = M.loc_key(weapon_loc)
  local p = key and data.custom[key]
  if p then return { fire = p.main, aim = p.alt, source = "custom " .. key } end
  if mode_name == "Disabled" then return { disabled = true, source = "common Disabled" } end
  p = mode_name and data.common[mode_name]
  if p then return { fire = p.main, aim = p.alt, source = "common " .. mode_name } end
  return nil
end

-- Why select() found nothing, in words, for the log.
function M.explain(data, mode_name, weapon_loc)
  if type(data) ~= "table" then return "no trigger data is loaded" end
  local key = M.loc_key(weapon_loc)
  local parts = {}
  parts[#parts + 1] = key and ("custom table (%d entries) has no key %s"):format(data.counts and data.counts.custom or 0, key) or "the weapon's name key could not be read, so the custom table was not tried"
  if not mode_name then
    parts[#parts + 1] = "the weapon's trigger mode could not be determined, so the common table was not tried"
  else
    parts[#parts + 1] = ("common table (%d entries) has no entry for mode %s"):format(data.counts and data.counts.common or 0, mode_name)
  end
  return table.concat(parts, "; ")
end

-- raw = { default = FColor, states = { {key=, value=}... }, damage = { {key=, value=}... } }
function M.lightbar(raw)
  local out = { states = {}, damage = {} }
  if type(raw) ~= "table" then return out end
  out.default = lightbar.rgb(raw.default)
  for _, e in ipairs(raw.states or {}) do
    local name = modes.bar_state.name(e.key)
    if name and type(e.value) == "table" then out.states[name] = e.value end
  end
  for _, e in ipairs(raw.damage or {}) do
    local c = lightbar.rgb(e.value)
    if type(e.key) == "number" and c then out.damage[e.key] = c end
  end
  return out
end

return M
