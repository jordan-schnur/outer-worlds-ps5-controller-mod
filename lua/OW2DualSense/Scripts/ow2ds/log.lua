-- Logging that cannot raise and that can say a thing once, so a failing game call
-- does not flood the console every poll.
local M = {}

local ORDER = { debug = 1, info = 2, warn = 3, error = 4, off = 5 }

function M.new(opts)
  opts = opts or {}
  local min = ORDER[opts.level] or ORDER.info
  local out = opts.print
  local seen = {}
  local L = {}

  local function emit(level, msg)
    if ORDER[level] < min or not out then return end
    pcall(out, "[OW2DualSense] " .. level .. ": " .. tostring(msg) .. "\n")
  end
  for level in pairs(ORDER) do
    if level ~= "off" then L[level] = function(msg) emit(level, msg) end end
  end
  function L.once(level, msg)
    local k = level .. "\0" .. tostring(msg)
    if seen[k] then return end
    seen[k] = true
    emit(level, msg)
  end
  return L
end

return M
