-- Turns the game's FLightBarStateData into one protocol line. Colours are FColor (0-255 per
-- channel, ArkansasLightBar.hpp). Pure.
local modes = require("ow2ds.modes")

local M = {}

local RESET = "lightbar reset"

-- Returns { r, g, b } as integers 0-255, or nil. Accepts upper or lower case channel names.
function M.rgb(c)
  if type(c) ~= "table" then return nil end
  local r, g, b = c.R or c.r, c.G or c.g, c.B or c.b
  if type(r) ~= "number" or type(g) ~= "number" or type(b) ~= "number" then return nil end
  if r ~= r or g ~= g or b ~= b then return nil end
  local out = {}
  for i, v in ipairs{ r, g, b } do out[i] = math.max(0, math.min(255, math.floor(v + 0.5))) end
  return out
end

local function seconds(d)
  if type(d) ~= "number" or d ~= d or d < 0.001 or d == math.huge then return nil end
  local s = ("%.3f"):format(d):gsub("0+$", ""):gsub("%.$", "")
  return s
end

function M.solid(rgb) return ("lightbar solid %d %d %d"):format(rgb[1], rgb[2], rgb[3]) end

-- state: { PresentationEffect, BaseColour, SecondaryColour, ColorCycleDuration }.
function M.to_line(state)
  if type(state) ~= "table" then return RESET end
  local effect = modes.effect.name(state.PresentationEffect)
  local base = M.rgb(state.BaseColour)
  local secs = seconds(state.ColorCycleDuration)

  if effect == "Rainbow" then
    return secs and ("lightbar rainbow " .. secs) or RESET
  end
  if effect == "TwoStateCycle" then
    local second = M.rgb(state.SecondaryColour)
    if base and second and secs then
      return ("lightbar cycle %d %d %d %d %d %d %s"):format(base[1], base[2], base[3], second[1], second[2], second[3], secs)
    end
  end
  if (effect == "Solid" or effect == "TwoStateCycle") and base then return M.solid(base) end
  return RESET
end

return M
