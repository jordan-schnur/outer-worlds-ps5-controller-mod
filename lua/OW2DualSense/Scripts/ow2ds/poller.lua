-- Turns successive world snapshots into state events. Pure, so polling logic can be
-- tested without the game. A nil field means "could not read it" and keeps the last value.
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

function M.new() return setmetatable({ prev = {} }, Poller) end

local FLAGS = {
  { "reloading", "reload_start", "reload_end" },
  { "paused", "pause", "unpause" },
  { "dead", "death", "revive" },
  { "loading", "level_change", "level_entered" },
}

function Poller:events(snap)
  local prev, out = self.prev, {}
  local function add(e) out[#out + 1] = e end

  local w = snap.weapon
  local wkey = w and (tostring(w.id) .. key(w.fire) .. key(w.aim) .. tostring(w.mode)) or nil
  -- One failed lookup must not flicker the triggers, so an unequip needs two polls in a row.
  prev.missing = (wkey == nil) and ((prev.missing or 0) + 1) or 0
  if wkey == nil and prev.wkey ~= nil and prev.missing < 2 then wkey = prev.wkey end
  if wkey ~= prev.wkey then
    if w then add({ type = "equip", fire = w.fire, aim = w.aim, mode = w.mode }) else add({ type = "unequip" }) end
    prev.wkey = wkey
  end

  for _, f in ipairs(FLAGS) do
    local v = snap[f[1]]
    if v ~= nil and (v and true or false) ~= (prev[f[1]] or false) then
      add({ type = v and f[2] or f[3] })
      prev[f[1]] = v and true or false
    end
  end

  if type(snap.health) == "number" and snap.health ~= prev.health then
    add({ type = "health", fraction = snap.health })
    prev.health = snap.health
  end

  local lb = snap.lightbar
  local lkey = lb and (tostring(lb.name) .. key(lb.data)) or nil
  if lkey ~= prev.lkey then
    if prev.lname and (not lb or lb.name ~= prev.lname) then add({ type = "lightbar_leave", name = prev.lname }) end
    if lb then add({ type = "lightbar_enter", name = lb.name, data = lb.data, colour = lb.colour }) end
    prev.lkey, prev.lname = lkey, lb and lb.name or nil
  end
  return out
end

return M
