-- Plain Lua table to indented text, for the data report. Pure; keys are sorted so reports compare.
local M = {}

local function key_text(k) return type(k) == "string" and k or ("[" .. tostring(k) .. "]") end

local function sorted_keys(t)
  local ks = {}
  for k in pairs(t) do ks[#ks + 1] = k end
  table.sort(ks, function(a, b)
    if type(a) == type(b) and (type(a) == "number" or type(a) == "string") then return a < b end
    return tostring(a) < tostring(b)
  end)
  return ks
end

function M.lines(v, opts)
  opts = opts or {}
  local out, max_lines = {}, opts.max_lines or 5000
  local function add(indent, s) if #out < max_lines then out[#out + 1] = string.rep("  ", indent) .. s end end
  local function walk(label, x, indent, depth)
    if type(x) ~= "table" then add(indent, ("%s = %s"):format(label, type(x) == "string" and ("%q"):format(x) or tostring(x))); return end
    if depth > (opts.max_depth or 8) then add(indent, label .. " = {...}"); return end
    add(indent, label .. ":")
    for _, k in ipairs(sorted_keys(x)) do walk(key_text(k), x[k], indent + 1, depth + 1) end
  end
  walk(opts.label or "data", v, 0, 0)
  if #out >= max_lines then out[#out + 1] = "-- truncated at " .. max_lines .. " lines" end
  return out
end

return M
