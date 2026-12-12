-- Decision logic for the CommonUI glyph switch, kept free of UE4SS so it can be tested.
-- The engine side is reached only through an `io` with get() and set(name).
local M = {}

local SONY = { "sony", "ps5", "playstation", "dualsense" }

local function lower(s) return tostring(s):lower() end

local function looks_sony(path)
  local p = lower(path)
  if p:find("xbox", 1, true) then return false end
  for _, k in ipairs(SONY) do if p:find(k, 1, true) then return true end end
  return false
end

-- entries: { path = object name, name = its GamepadName }. Returns the Sony gamepad
-- names found, without blanks or repeats, in discovery order.
function M.discover(entries)
  local out, seen = {}, {}
  for _, e in ipairs(entries) do
    local n = e.name
    if looks_sony(e.path or "") and n ~= nil and tostring(n) ~= "" and tostring(n) ~= "None" and not seen[tostring(n)] then
      seen[tostring(n)] = true
      out[#out + 1] = tostring(n)
    end
  end
  return out
end

function M.candidates(discovered, defaults)
  local out, seen = {}, {}
  for _, list in ipairs{ discovered, defaults } do
    for _, n in ipairs(list) do
      if not seen[n] then seen[n] = true; out[#out + 1] = n end
    end
  end
  return out
end

local function text(v) if v == nil then return nil end return tostring(v) end

-- Sets each candidate and trusts only the read-back. Restores the original name when
-- nothing sticks, including when a candidate stuck as some other name.
function M.try_switch(io, candidates)
  local result = { ok = false, tried = {}, errors = 0 }
  local before = text(io.get())
  result.before = before
  for _, c in ipairs(candidates) do
    if before == c then result.ok, result.name = true, c; return result end
  end
  for _, c in ipairs(candidates) do
    result.tried[#result.tried + 1] = c
    local ok = pcall(io.set, c)
    if not ok then result.errors = result.errors + 1 end
    local got = text(io.get())
    if ok and got == c then result.ok, result.name, result.after = true, c, got; return result end
  end
  result.after = text(io.get())
  if before ~= nil and result.after ~= before then
    pcall(io.set, before)
    result.restored = true
  end
  return result
end

-- Rate limiter for re-applying. A refusal backs off for longer, unless the subsystem
-- instance changed (a new local player), which gets a fresh try after the short interval.
function M.new_gate(opts)
  local g = { interval = opts.interval or 5, refused_interval = opts.refused_interval or 60 }

  function g:due(now, current, id)
    if self.applied and current ~= nil and tostring(current) == self.applied then return false end
    if self.last_attempt then
      local wait = (self.refused and id == self.last_id) and self.refused_interval or self.interval
      if now - self.last_attempt < wait then return false end
    end
    return true
  end

  function g:record(now, id, result)
    self.last_attempt, self.last_id = now, id
    self.refused = not result.ok
    self.applied = result.ok and result.name or nil
  end

  return g
end

return M
