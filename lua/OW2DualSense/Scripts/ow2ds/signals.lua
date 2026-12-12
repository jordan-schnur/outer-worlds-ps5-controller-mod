-- Light bar states that come from watching a number change between polls (docs/lua-mod.md,
-- "Poisoning and the med kit"). Pure; the clock and the readings are passed in.
local M = {}

local function num(v) return type(v) == "number" and v == v and v ~= math.huge and v ~= -math.huge and v or nil end

-- Radiation exposure (UHealthComponent.GetNormalizedRadToxicity, 0 to 1). Whether this is the quantity
-- behind the game's "zyranium poisoning" state is unverified, so the thresholds are guesses: the state
-- shows from 2 percent and ends below 0.5 percent, which stops a value hovering at one number
-- from flickering the bar.
M.POISON_ON, M.POISON_OFF = 0.02, 0.005

local Poison = {}
Poison.__index = Poison
-- A value that cannot be read keeps the state, but only for POISON_UNKNOWN_LIMIT polls in a row; after that
-- the bar is let go rather than left lit by a read that no longer works.
M.POISON_UNKNOWN_LIMIT = 4
function M.new_poison() return setmetatable({ on = false, unknown = 0 }, Poison) end
function Poison:observe(v)
  v = num(v)
  if v ~= nil then
    self.unknown = 0
    if self.on then self.on = v > M.POISON_OFF else self.on = v >= M.POISON_ON end
  else
    self.unknown = self.unknown + 1
    if self.unknown >= M.POISON_UNKNOWN_LIMIT then self.on = false end
  end
  return self.on
end
function Poison:reset() self.on, self.unknown = false, 0 end

-- Med kit use (UMedKitComponent.GetCurrentToxicity). A dose raises it and it only drains slowly, so a rise
-- between two polls is a use. The state shows for HOLD seconds from the poll that saw it.
M.MEDKIT_HOLD = 2.5

local Medkit = {}
Medkit.__index = Medkit
function M.new_medkit() return setmetatable({ last = nil, until_t = nil }, Medkit) end
function Medkit:observe(now, v)
  v = num(v)
  if v ~= nil then
    if self.last ~= nil and v > self.last then self.until_t = now + M.MEDKIT_HOLD end
    self.last = v
  end
  return self.until_t ~= nil and now < self.until_t
end
function Medkit:reset() self.last, self.until_t = nil, nil end

return M
