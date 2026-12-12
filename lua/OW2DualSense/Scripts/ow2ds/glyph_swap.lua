-- Decisions for the glyph swap, with no UE4SS calls. The swap points the Xbox icon data
-- property at the object the Sony property holds; everything about whether that is safe
-- to attempt is decided here from plain descriptions of the game's objects.
local M = {}

M.XBOX = "XboxControllerData"
M.SONY = "SonyControllerData"

local SOFT = { SoftObjectProperty = true, SoftClassProperty = true }

-- h describes one holder object; see tests for the shape. Returns { action, reason }.
function M.evaluate(h, book)
  local function skip(why) return { action = "skip", reason = why } end
  if not h.valid then return skip("holder object is not valid: " .. tostring(h.path)) end
  for _, pair in ipairs{ { M.XBOX, h.xbox }, { M.SONY, h.sony } } do
    if not (pair[2] and pair[2].reflected) then
      return skip(("%s is not a reflected property of the class %s"):format(pair[1], tostring(h.class)))
    end
  end
  if SOFT[h.xbox.ptype] or SOFT[h.sony.ptype] then
    return { action = "stop_soft", reason = ("a property is a soft reference (%s=%s, %s=%s); not writing a soft pointer. %s value looks like: %s; %s value looks like: %s"):format(
      M.XBOX, h.xbox.ptype, M.SONY, h.sony.ptype, M.XBOX, tostring(h.xbox_value and h.xbox_value.text), M.SONY, tostring(h.sony_value and h.sony_value.text)) }
  end
  for _, pair in ipairs{ { M.XBOX, h.xbox }, { M.SONY, h.sony } } do
    if pair[2].ptype ~= "ObjectProperty" then
      return skip(("%s has property type %s, not ObjectProperty"):format(pair[1], tostring(pair[2].ptype)))
    end
  end
  for _, pair in ipairs{ { M.XBOX, h.xbox_value }, { M.SONY, h.sony_value } } do
    local v = pair[2]
    if not (v and v.real) then return skip(("%s value is not a real object"):format(pair[1])) end
    if not v.valid then return skip(("%s value is not valid: %s"):format(pair[1], tostring(v.path))) end
    if not v.path then return skip(("%s value has no readable path"):format(pair[1])) end
  end
  if h.xbox_value.path == h.sony_value.path then
    local ours = book and book:state(h.path, h.xbox_value.path) == "in_place"
    return { action = "already", reason = ours and "swapped by this mod already" or ("%s already holds the same object as %s (not by this mod): %s"):format(M.XBOX, M.SONY, tostring(h.sony_value.path)) }
  end
  if h.xbox_value.class ~= h.sony_value.class then
    return skip(("the two values are different classes: %s is %s, %s is %s"):format(M.XBOX, tostring(h.xbox_value.class), M.SONY, tostring(h.sony_value.class)))
  end
  return { action = "swap", reason = "preconditions hold" }
end

-- Remembers what was there before, so a restore is possible and a second run can tell.
function M.new_book()
  local b = { entries = {} }

  function b:record(path, original, orig_path, new_path)
    local e = self.entries[path]
    if not e then
      e = { original = original, original_path = orig_path, writes = 0 }
      self.entries[path] = e
    end
    e.new_path = new_path
    e.writes = e.writes + 1
  end

  function b:original(path) return self.entries[path] and self.entries[path].original end
  function b:original_path(path) return self.entries[path] and self.entries[path].original_path end

  -- "in_place": the property still holds what we wrote; "reverted": it holds something else; "none".
  function b:state(path, current_path)
    local e = self.entries[path]
    if not e then return "none" end
    return current_path == e.new_path and "in_place" or "reverted"
  end

  function b:can_reapply(path)
    local e = self.entries[path]
    return not e or e.writes < 3
  end

  -- current_path_of(path) reads the property's present value; only entries still holding our write are restored.
  function b:restore_plan(current_path_of)
    local plan = {}
    for path, e in pairs(self.entries) do
      if current_path_of(path) == e.new_path then plan[#plan + 1] = { path = path, original = e.original, original_path = e.original_path } end
    end
    table.sort(plan, function(a, c) return a.path < c.path end)
    return plan
  end

  function b:forget(path) self.entries[path] = nil end
  return b
end

function M.new_timer(interval)
  local t = { last = nil }
  function t:due(now)
    if self.last == nil or now - self.last >= interval then self.last = now; return true end
    return false
  end
  return t
end

return M
