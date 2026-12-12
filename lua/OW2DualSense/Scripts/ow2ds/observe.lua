-- Observe mode (docs/lua-mod.md, "Recording a session"): a feature set to "observe" makes all its reads
-- but sends nothing. Its results are split off the snapshot the real state machine sees, and a shadow
-- poller and state machine, fed the whole snapshot, say what would have been sent. Pure.
local poller_mod = require("ow2ds.poller")
local state_mod = require("ow2ds.state")

local M = {}
local Observer = {}
Observer.__index = Observer

-- What each feature adds to a snapshot: a field, or a light bar state.
M.FEATURES = {
  pause = { field = "paused" },
  rechamber = { field = "rechambering" },
  lightbar_poison = { bar = "ZyraniumPoisoning" },
  lightbar_medkit = { bar = "MedKit" },
}
local TARGETS = { "left", "right", "resting", "lightbar", "feel", "haptics" }

-- opts: modes ({ feature = true|false|"observe" }), state_opts (as for state.new)
function M.new(opts)
  local self = setmetatable({ fields = {}, bars = {}, active = false, apart = {} }, Observer)
  for name, f in pairs(M.FEATURES) do
    if (opts.modes or {})[name] == "observe" then
      self.active = true
      if f.field then self.fields[f.field] = true end
      if f.bar then self.bars[f.bar] = true end
    end
  end
  if self.active then
    self.poller = poller_mod.new()
    self.state = state_mod.new(opts.state_opts)
  end
  return self
end

-- The snapshot for the real state machine: a copy without the observed features' results.
function Observer:split(snap)
  if not self.active then return snap end
  local out = {}
  for k, v in pairs(snap) do if not self.fields[k] then out[k] = v end end
  if type(snap.bars) == "table" then
    out.bars = {}
    for name, data in pairs(snap.bars) do if not self.bars[name] then out.bars[name] = data end end
  end
  return out
end

-- Whether a shadow event comes from an observed feature.
function Observer:_own(ev)
  if ev.type == "lightbar_enter" or ev.type == "lightbar_leave" then return self.bars[ev.name] == true end
  for field in pairs(self.fields) do
    for _, f in ipairs(poller_mod.FLAGS) do
      if f[1] == field and (ev.type == f[2] or ev.type == f[3]) then return true end
    end
  end
  return false
end

-- Feeds the whole snapshot to the shadow; returns the messages for the log: each observed hold or light
-- bar state that starts or ends, then each line the shadow sends where it differs from what the real
-- state machine holds, or where it ends such a difference.
function Observer:step(snap, real_state)
  if not self.active then return {} end
  local out, changed = {}, {}
  for _, ev in ipairs(self.poller:events(snap)) do
    if self:_own(ev) then
      local hold = poller_mod.describe_hold(ev)
      if hold then out[#out + 1] = hold
      elseif ev.type == "lightbar_enter" then out[#out + 1] = "light bar state enters: " .. ev.name
      else out[#out + 1] = "light bar state leaves: " .. ev.name end
    end
    for _, line in ipairs(self.state:handle(ev)) do changed[line] = true end
  end
  for _, t in ipairs(TARGETS) do
    local mine, real = self.state.sent[t], real_state.sent[t]
    local apart = mine ~= real
    if changed[mine] and (apart or self.apart[t]) then out[#out + 1] = "would send: " .. mine end
    self.apart[t] = apart
  end
  return out
end

return M
