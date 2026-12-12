-- "World settling" guard. FindFirstOf can hand back world-owned objects that are being torn down
-- during a level load, and IsValid() does not always catch it (run 7 crashed that way). So when the
-- player controller is missing or its identity (full name) differs from the previous poll, nothing
-- but finding the controller is touched for a settle period, and the triggers are released.
local M = {}
local Settle = {}
Settle.__index = Settle

function M.new(seconds)
  return setmetatable({ seconds = seconds, id = nil, since = nil }, Settle)
end

-- Returns true when it is safe to read below the controller. `id` is the controller's full name, or
-- nil when there is no controller.
function Settle:observe(now, id)
  if id == nil then
    self.id, self.since = nil, nil
    return false
  end
  if id ~= self.id then
    self.id, self.since = id, now
  end
  return now - self.since >= self.seconds
end

return M
