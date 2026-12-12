-- Validates the user's config.lua against defaults, so a typo there cannot stop the mod.
local M = {}

-- One flag per stage, so a failure in one cannot stop the others; all on by default.
M.DEFAULTS = {
  data = true,      -- (a) load the two data assets into plain tables and write a data report
  triggers = true,  -- (b) follow the equipped weapon and send trigger lines
  release = true,   -- (c) release the triggers when paused, reloading, holstered or dead
  lightbar = true,  -- (d) light bar default colour and states
  glyphs = true,    -- (e) the PlayStation icon swap
  probe = false,
  probe_path = nil,
  log_level = "info",
  poll_ms = 250,
  default_lightbar = nil,
}

local LEVELS = { debug = true, info = true, warn = true, error = true, off = true }

local function clamp(v, lo, hi) return math.max(lo, math.min(hi, v)) end

function M.resolve(user)
  local s = {}
  for k, v in pairs(M.DEFAULTS) do s[k] = v end
  if type(user) ~= "table" then return s end

  for _, k in ipairs{ "data", "triggers", "release", "lightbar", "glyphs", "probe" } do
    if type(user[k]) == "boolean" then s[k] = user[k] end
  end
  if type(user.probe_path) == "string" and user.probe_path ~= "" then s.probe_path = user.probe_path end
  if LEVELS[user.log_level] then s.log_level = user.log_level end
  if type(user.poll_ms) == "number" and user.poll_ms == user.poll_ms then
    s.poll_ms = clamp(math.floor(user.poll_ms), 50, 5000)
  end
  local c = user.default_lightbar
  if type(c) == "table" and type(c[1]) == "number" and type(c[2]) == "number" and type(c[3]) == "number" then
    s.default_lightbar = {}
    for i = 1, 3 do s.default_lightbar[i] = clamp(math.floor(c[i] + 0.5), 0, 255) end
  end
  return s
end

return M
