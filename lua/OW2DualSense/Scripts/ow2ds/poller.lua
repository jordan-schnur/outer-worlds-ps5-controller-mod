-- Turns successive world snapshots into state events. Pure, so polling logic can be tested
-- without the game. A nil field means "could not read it" and keeps the last value.
local M = {}
local Poller = {}
Poller.__index = Poller

local function key(v)
  if type(v) ~= "table" then return tostring(v) end
  local ks = {}
  for k in pairs(v) do ks[#ks + 1] = tostring(k) end
  table.sort(ks)
  local out = {}
  for _, k in ipairs(ks) do
    local val = v[k]
    if val == nil then val = v[tonumber(k)] end
    out[#out + 1] = k .. "=" .. key(val)
  end
  return "{" .. table.concat(out, ",") .. "}"
end

function M.new() return setmetatable({ prev = { bars = {} } }, Poller) end

local FLAGS = {
  { "reloading", "reload_start", "reload_end" },
  { "holstered", "holster", "unholster" },
  { "empty", "empty_start", "empty_end" },
  { "rechambering", "rechamber_start", "rechamber_end" },
  { "blocking", "block_start", "block_end" },
  { "paused", "pause", "unpause" },
  { "dead", "death", "revive" },
  { "loading", "level_change", "level_entered" },
}

-- The log line for an event that starts or ends a hold, by the hold's name; nil for any other event.
-- A hold that never ends is the first thing to look for when a trigger goes quiet.
local HOLD_NAMES = {
  reloading = "reload", holstered = "holster", empty = "empty", rechambering = "rechamber",
  blocking = "block", paused = "pause", dead = "dead", loading = "loading",
}
local HOLD_EVENTS = {}
for _, f in ipairs(FLAGS) do
  local name = assert(HOLD_NAMES[f[1]], "poller: hold without a log name: " .. f[1])
  HOLD_EVENTS[f[2]] = "hold starts: " .. name
  HOLD_EVENTS[f[3]] = "hold ends: " .. name
end
-- A rechamber starts and ends with every shot of a weapon that cycles, so it is logged at debug.
local DEBUG_HOLDS = { rechamber_start = true, rechamber_end = true }
-- Returns the text and the log level for it.
M.FLAGS = FLAGS
function M.describe_hold(ev)
  local text = HOLD_EVENTS[ev.type]
  if text == nil then return nil end
  return text, DEBUG_HOLDS[ev.type] and "debug" or "info"
end

-- snapshot: { weapon = { id, fire, aim, disabled, feel, melee }|nil, reloading, holstered, empty, rechambering, blocking, paused, dead, loading,
--             bars = { name = data }|nil, default = rgb|nil, weapon_known = bool }
-- weapon_known false means the weapon lookup itself failed this poll (kept distinct from "no weapon").
function Poller:events(snap)
  local prev, out = self.prev, {}
  local function add(e) out[#out + 1] = e end

  if snap.weapon_known ~= false then
    local w = snap.weapon
    local wkey = w and (tostring(w.id) .. key(w.fire) .. key(w.aim) .. tostring(w.disabled) .. tostring(w.melee) .. key(w.feel)) or nil
    -- One failed lookup must not flicker the triggers, so an unequip needs two polls in a row.
    prev.missing = (wkey == nil) and ((prev.missing or 0) + 1) or 0
    if wkey == nil and prev.wkey ~= nil and prev.missing < 2 then wkey = prev.wkey end
    if wkey ~= prev.wkey then
      if w then add({ type = "equip", fire = w.fire, aim = w.aim, disabled = w.disabled, feel = w.feel, melee = w.melee }) else add({ type = "unequip" }) end
      prev.wkey = wkey
    end
  end

  for _, f in ipairs(FLAGS) do
    local v = snap[f[1]]
    if v ~= nil and (v and true or false) ~= (prev[f[1]] or false) then
      add({ type = v and f[2] or f[3] })
      prev[f[1]] = v and true or false
    end
  end

  if snap.bars ~= nil then
    local now = snap.bars
    local names = {}
    for name in pairs(now) do names[#names + 1] = name end
    table.sort(names)
    for _, name in ipairs(names) do
      local k = key(now[name])
      if prev.bars[name] ~= k then add({ type = "lightbar_enter", name = name, data = now[name] }); prev.bars[name] = k end
    end
    local gone = {}
    for name in pairs(prev.bars) do if now[name] == nil then gone[#gone + 1] = name end end
    table.sort(gone)
    for _, name in ipairs(gone) do add({ type = "lightbar_leave", name = name }); prev.bars[name] = nil end
  end

  if snap.default ~= nil then
    local k = key(snap.default)
    if k ~= prev.default then add({ type = "lightbar_default", rgb = snap.default }); prev.default = k end
  end
  return out
end

return M
