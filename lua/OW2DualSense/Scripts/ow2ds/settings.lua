-- Validates the user's config.lua against defaults, so a typo there cannot stop the mod.
local M = {}

M.DEFAULTS = {
  triggers = true,
  lightbar = true,
  -- The first strategy uses the engine's own switch and reads the result back, and restores the
  -- original name when it is refused, so it is on by default despite being unverified in game.
  glyphs = true,
  probe = false,
  probe_path = nil,
  log_level = "info",
  poll_ms = 100,
  default_lightbar = nil,
  lightbar_colour = "auto",
  low_health = nil,
}

local LEVELS = { debug = true, info = true, warn = true, error = true, off = true }
local COLOURS = { auto = true, float = true, byte = true }

local function clamp(v, lo, hi) return math.max(lo, math.min(hi, v)) end

function M.resolve(user)
  local s = {}
  for k, v in pairs(M.DEFAULTS) do s[k] = v end
  if type(user) ~= "table" then return s end

  for _, k in ipairs{ "triggers", "lightbar", "glyphs", "probe" } do
    if type(user[k]) == "boolean" then s[k] = user[k] end
  end
  if type(user.probe_path) == "string" and user.probe_path ~= "" then s.probe_path = user.probe_path end
  if LEVELS[user.log_level] then s.log_level = user.log_level end
  if COLOURS[user.lightbar_colour] then s.lightbar_colour = user.lightbar_colour end
  if type(user.poll_ms) == "number" and user.poll_ms == user.poll_ms then
    s.poll_ms = clamp(math.floor(user.poll_ms), 20, 5000)
  end
  local c = user.default_lightbar
  if type(c) == "table" and type(c[1]) == "number" and type(c[2]) == "number" and type(c[3]) == "number" then
    s.default_lightbar = {}
    for i = 1, 3 do s.default_lightbar[i] = clamp(math.floor(c[i] + 0.5), 0, 255) end
  end
  if type(user.low_health) == "number" and user.low_health > 0 and user.low_health <= 1 then
    s.low_health = user.low_health
  end
  return s
end

return M
