-- Shared by every test file: path setup, assertions, and the protocol validator.
local H = {}

local dir = (debug.getinfo(1, "S").source:match("^@(.*)[/\\]") or ".")
package.path = dir .. "/../OW2DualSense/Scripts/?.lua;" .. package.path

local passed, failed = 0, 0

function H.eq(actual, expected, label)
  if actual == expected then passed = passed + 1; return end
  failed = failed + 1
  io.stderr:write(("FAIL %s\n  expected: %s\n  actual:   %s\n"):format(label or "?", tostring(expected), tostring(actual)))
end

function H.truthy(v, label) H.eq(not not v, true, label) end

function H.list_eq(actual, expected, label)
  H.eq(table.concat(actual, "|"), table.concat(expected, "|"), label)
end

-- Reports line validity against the protocol table in docs/architecture.md.
function H.valid_line(line)
  local t = {}
  for tok in line:gmatch("[^ ]+") do t[#t + 1] = tok end
  if line ~= table.concat(t, " ") or #t == 0 then return false end
  local function int(s, lo, hi)
    if not s or not s:match("^%d+$") then return false end
    local n = tonumber(s)
    return n >= lo and n <= hi
  end
  local function pos(s) local n = tonumber(s); return n and n > 0 and s:match("^%d+%.?%d*$") ~= nil end
  local c = t[1]
  if c == "hello" then return #t == 2 and t[2] == "1" end
  if c == "reset" then return #t == 1 end
  if c == "haptics" then return #t == 2 and (t[2] == "pause" or t[2] == "resume") end
  if c == "trigger" then
    local side, kind = t[2], t[3]
    if side ~= "left" and side ~= "right" and side ~= "both" then return false end
    if kind == "off" then return #t == 3 end
    if kind == "feedback" then return #t == 5 and int(t[4], 0, 9) and int(t[5], 0, 8) end
    if kind == "weapon" then
      if #t ~= 6 or not int(t[4], 2, 7) or not int(t[5], 3, 8) or not int(t[6], 0, 8) then return false end
      return tonumber(t[5]) > tonumber(t[4])
    end
    if kind == "vibration" then return #t == 6 and int(t[4], 0, 9) and int(t[5], 0, 8) and int(t[6], 0, 255) end
    if kind == "slope" then
      if #t ~= 7 or not int(t[4], 0, 8) or not int(t[5], 1, 9) or not int(t[6], 1, 8) or not int(t[7], 1, 8) then return false end
      return tonumber(t[5]) > tonumber(t[4])
    end
    if kind == "multifeedback" then
      if #t ~= 13 then return false end
      for i = 4, 13 do if not int(t[i], 0, 8) then return false end end
      return true
    end
    if kind == "multivibration" then
      if #t ~= 14 or not int(t[4], 0, 255) then return false end
      for i = 5, 14 do if not int(t[i], 0, 8) then return false end end
      return true
    end
    return false
  end
  -- The Lua mod sends only the [game] settings, which the DLL does not save.
  -- With game_menu on it also sends live sets for the rows menu_rows.lua lists, also never saved.
  if c == "set" then
    local game = { ["game.rumble"] = true, ["game.adaptive_triggers"] = true, ["game.lightbar"] = true }
    if #t ~= 3 then return false end
    if game[t[2]] then return t[3] == "yes" or t[3] == "no" end
    for _, r in ipairs(require("ow2ds.menu_rows").ROWS) do
      if r.id == t[2] then
        if r.kind == "bool" then return t[3] == "yes" or t[3] == "no" end
        local n = t[3]:match("^%d+%.?%d*$") and tonumber(t[3])
        return n ~= nil and n >= r.min and n <= r.max
      end
    end
    return false
  end
  if c == "triggerfeel" then
    local side, mode = t[2], t[3]
    if side ~= "left" and side ~= "right" and side ~= "both" then return false end
    if mode == "off" then return #t == 3 end
    local MODES = { semiautomatic = true, automatic = true, burst = true, charge = true, burstcharge = true, melee = true }
    if not MODES[mode] or #t < 4 or (#t > 6 and #t ~= 12) or not int(t[4], 0, 10000) then return false end
    if #t >= 5 and not int(t[5], 0, 20) then return false end
    if #t >= 6 and not int(t[6], 0, 30000) then return false end
    if #t == 12 then
      local max = { 8, 255, 100, 8, 9, 9 }
      for i = 1, 6 do if not int(t[6 + i], 0, max[i]) then return false end end
    end
    return true
  end
  if c == "lightbar" then
    if t[2] == "reset" then return #t == 2 end
    if t[2] == "solid" or t[2] == "resting" then return #t == 5 and int(t[3], 0, 255) and int(t[4], 0, 255) and int(t[5], 0, 255) end
    if t[2] == "cycle" then
      return #t == 9 and int(t[3], 0, 255) and int(t[4], 0, 255) and int(t[5], 0, 255)
        and int(t[6], 0, 255) and int(t[7], 0, 255) and int(t[8], 0, 255) and pos(t[9])
    end
    if t[2] == "rainbow" then return #t == 3 and pos(t[3]) end
    return false
  end
  return false
end

function H.all_valid(lines, label)
  for _, l in ipairs(lines) do H.truthy(H.valid_line(l), (label or "line") .. " valid: " .. l) end
end

function H.done(name)
  print(("%s: %d passed, %d failed"):format(name, passed, failed))
  if failed > 0 then os.exit(1) end
end

return H
