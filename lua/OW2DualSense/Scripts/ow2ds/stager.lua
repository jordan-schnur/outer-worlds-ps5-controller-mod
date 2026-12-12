-- Stages the features so one failure does not block the rest and the log shows how far a run
-- got: each stage has its own flag and its own first-activation time. Pure.
local M = {}
local Stager = {}
Stager.__index = Stager

-- stages: { { id=, enabled=bool, after=seconds }... } where `after` is measured from `start`.
function M.new(stages, start)
  local self = setmetatable({ stages = {}, order = {}, start = start, announced = {}, failed = {} }, Stager)
  for _, s in ipairs(stages) do
    self.stages[s.id] = s
    self.order[#self.order + 1] = s.id
  end
  return self
end

function Stager:active(id, now)
  local s = self.stages[id]
  return s ~= nil and s.enabled and not self.failed[id] and now - self.start >= s.after
end

-- Stage ids that became active since the last call, in order.
function Stager:newly_active(now)
  local out = {}
  for _, id in ipairs(self.order) do
    if not self.announced[id] and self:active(id, now) then self.announced[id] = true; out[#out + 1] = id end
  end
  return out
end

-- A stage whose code raised is switched off for the run; the others continue.
function Stager:fail(id) self.failed[id] = true end

return M
