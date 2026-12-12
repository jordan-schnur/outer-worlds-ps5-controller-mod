-- Turns the game's light bar state data into one protocol line. Pure.
local M = {}

-- Order from the recon's listing; unverified, kept here only.
M.EFFECT_ORDER = { "Solid", "TwoStateCycle", "Rainbow" }
M.EFFECT_NUMBERS = {}
for i, name in ipairs(M.EFFECT_ORDER) do M.EFFECT_NUMBERS[name] = i - 1 end

local RESET = "lightbar reset"

local function effect_name(e)
  if type(e) == "number" then return M.EFFECT_ORDER[e + 1] end
  if type(e) == "string" then
    local name = e:match("([^:]+)$")
    if M.EFFECT_NUMBERS[name] then return name end
  end
  return nil
end

local function srgb_encode(c)
  if c <= 0.0031308 then return c * 12.92 end
  return 1.055 * c ^ (1 / 2.4) - 0.055
end

-- encoding: "float" (FLinearColor, 0-1), "byte" (FColor, 0-255) or "auto".
-- Auto cannot tell FLinearColor(1,1,1) from FColor(1,1,1); the game layer knows the
-- property's type and should pass it. Auto treats any channel above 1 as bytes.
local function channels(c, encoding, srgb)
  if type(c) ~= "table" then return nil end
  local r, g, b = c.R or c.r, c.G or c.g, c.B or c.b
  if type(r) ~= "number" or type(g) ~= "number" or type(b) ~= "number" then return nil end
  if r ~= r or g ~= g or b ~= b then return nil end
  if encoding == "auto" then
    encoding = (r > 1 or g > 1 or b > 1) and "byte" or "float"
  end
  local out = {}
  for i, v in ipairs{ r, g, b } do
    if encoding == "float" then
      v = math.max(0, math.min(1, v))
      if srgb then v = srgb_encode(v) end
      v = v * 255
    end
    out[i] = math.max(0, math.min(255, math.floor(v + 0.5)))
  end
  return out
end

local function seconds(d)
  if type(d) ~= "number" or d ~= d or d < 0.001 or d == math.huge then return nil end
  local s = ("%.3f"):format(d):gsub("0+$", ""):gsub("%.$", "")
  return s
end

-- opts.colour: "float" | "byte" | "auto" (default). opts.srgb: encode linear floats
-- for display; off by default because whether the game's values are linear is unknown.
function M.to_line(state, opts)
  opts = opts or {}
  if type(state) ~= "table" then return RESET end
  local enc = opts.colour or "auto"
  local effect = effect_name(state.PresentationEffect)
  local base = channels(state.BaseColour, enc, opts.srgb)
  local secs = seconds(state.ColorCycleDuration)

  if effect == "Rainbow" then
    return secs and ("lightbar rainbow " .. secs) or RESET
  end
  if effect == "TwoStateCycle" then
    local second = channels(state.SecondaryColour, enc, opts.srgb)
    if base and second and secs then
      return ("lightbar cycle %d %d %d %d %d %d %s"):format(base[1], base[2], base[3], second[1], second[2], second[3], secs)
    end
  end
  if (effect == "Solid" or effect == "TwoStateCycle") and base then
    return ("lightbar solid %d %d %d"):format(base[1], base[2], base[3])
  end
  return RESET
end

return M
