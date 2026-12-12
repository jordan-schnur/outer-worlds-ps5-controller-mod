-- The local data file `ow2ds_data.lua`, produced by tools/data-to-lua.py from the two assets
-- extracted out of the game's archives. It is the first source of trigger and light bar data;
-- the running game is not asked. Schema (docs/lua-mod.md has the full text):
--   return { format = 1, triggers = { common = {...}, custom = {...} }, lightbar = {...} }
-- Pure: the file text is passed in, and it is evaluated with no globals.
local datatables = require("ow2ds.datatables")
local modes = require("ow2ds.modes")

local M = {}

M.FORMAT = 1

-- Evaluates the text as a Lua chunk with an empty environment, so a data file cannot call anything.
function M.parse(text, name)
  if type(text) ~= "string" then return nil, "no text" end
  local chunk, err = load(text, "=" .. (name or "ow2ds_data.lua"), "t", {})
  if not chunk then return nil, err end
  local ok, res = pcall(chunk)
  if not ok then return nil, tostring(res) end
  if type(res) ~= "table" then return nil, "the file must return a table" end
  return res
end

function M.read(path, open, name)
  local f = (open or io.open)(path, "r")
  if not f then return nil, "not found" end
  local text = f:read("a")
  f:close()
  return M.parse(text, name)
end

local function isint(v) return type(v) == "number" and v == math.floor(v) end

local PROFILE_INTS = { "SlopeStartPos", "SlopeEndPos", "SlopeStartStrength", "SlopeEndStrength", "FeedbackPosition", "FeedbackStrength",
  "WeaponStartPos", "WeaponEndPos", "WeaponStrength", "VibrationPosition", "VibrationAmplitude", "VibrationFrequency", "MultiPosVibeFrequency", "Priority" }

local function check_profile(p, path, errs)
  if p == nil then return end
  if type(p) ~= "table" then errs[#errs + 1] = path .. ": a profile must be a table"; return end
  if not isint(p.ProfileType) or modes.profile_type.names[p.ProfileType] == nil then
    errs[#errs + 1] = path .. ".ProfileType: must be an EAdaptiveTriggerProfileType number (0-6), got " .. tostring(p.ProfileType)
  end
  for _, f in ipairs(PROFILE_INTS) do
    if p[f] ~= nil and not isint(p[f]) then errs[#errs + 1] = path .. "." .. f .. ": must be an integer, got " .. tostring(p[f]) end
  end
  for _, f in ipairs{ "MultiPosFBStrengths", "MultiPosVibeAmplitudes" } do
    local v = p[f]
    if v ~= nil then
      if type(v) ~= "table" then errs[#errs + 1] = path .. "." .. f .. ": must be a list of ten integers"
      else
        for i = 1, 10 do
          if not isint(v[i]) then errs[#errs + 1] = ("%s.%s[%d]: must be an integer (the list has ten zones)"):format(path, f, i) end
        end
      end
    end
  end
end

local function check_colour(c, path, errs, optional)
  if c == nil then if not optional then errs[#errs + 1] = path .. ": missing colour" end return end
  if type(c) ~= "table" then errs[#errs + 1] = path .. ": a colour must be { R=, G=, B= }"; return end
  for _, ch in ipairs{ "R", "G", "B" } do
    local v = c[ch]
    if not isint(v) or v < 0 or v > 255 then errs[#errs + 1] = ("%s.%s: must be an integer 0-255, got %s"):format(path, ch, tostring(v)) end
  end
end

-- Returns a list of error strings, each naming the path of the field at fault; empty when valid.
function M.validate(t)
  local errs = {}
  if type(t) ~= "table" then return { "the file must return a table" } end
  if t.format ~= M.FORMAT then errs[#errs + 1] = ("format: must be %d, got %s"):format(M.FORMAT, tostring(t.format)) end
  if t.triggers == nil and t.lightbar == nil then errs[#errs + 1] = "the file has neither a triggers nor a lightbar section" end
  local tr = t.triggers
  if tr ~= nil then
    if type(tr) ~= "table" then errs[#errs + 1] = "triggers: must be a table"
    else
      for k, v in pairs(tr.common or {}) do
        if not isint(k) or modes.trigger_mode.names[k] == nil then errs[#errs + 1] = "triggers.common[" .. tostring(k) .. "]: the key must be an EAdaptiveTriggerMode number (0-7)"
        elseif type(v) ~= "table" then errs[#errs + 1] = "triggers.common[" .. k .. "]: must be a table"
        else
          check_profile(v.MainFireProfile, ("triggers.common[%d].MainFireProfile"):format(k), errs)
          check_profile(v.AlternativeFireProfile, ("triggers.common[%d].AlternativeFireProfile"):format(k), errs)
        end
      end
      for i, e in ipairs(tr.custom or {}) do
        local base = ("triggers.custom[%d]"):format(i)
        if type(e) ~= "table" then errs[#errs + 1] = base .. ": must be a table"
        else
          if not isint(e.StringTableID) then errs[#errs + 1] = base .. ".StringTableID: must be an integer" end
          if not isint(e.StringID) then errs[#errs + 1] = base .. ".StringID: must be an integer" end
          check_profile(e.MainFireProfile, base .. ".MainFireProfile", errs)
          check_profile(e.AlternativeFireProfile, base .. ".AlternativeFireProfile", errs)
        end
      end
    end
  end
  local lb = t.lightbar
  if lb ~= nil then
    if type(lb) ~= "table" then errs[#errs + 1] = "lightbar: must be a table"
    else
      check_colour(lb.DefaultColour, "lightbar.DefaultColour", errs, true)
      for k, s in pairs(lb.LightBarStates or {}) do
        local base = "lightbar.LightBarStates[" .. tostring(k) .. "]"
        if not isint(k) or modes.bar_state.names[k] == nil then errs[#errs + 1] = base .. ": the key must be an ELightBarStateName number (0-5)"
        elseif type(s) ~= "table" then errs[#errs + 1] = base .. ": must be a table"
        else
          if not isint(s.PresentationEffect) or modes.effect.names[s.PresentationEffect] == nil then errs[#errs + 1] = base .. ".PresentationEffect: must be an ELightBarEffectType number (0-2)" end
          check_colour(s.BaseColour, base .. ".BaseColour", errs, true)
          check_colour(s.SecondaryColour, base .. ".SecondaryColour", errs, true)
          if s.ColorCycleDuration ~= nil and (type(s.ColorCycleDuration) ~= "number" or s.ColorCycleDuration < 0) then errs[#errs + 1] = base .. ".ColorCycleDuration: must be a number of seconds, 0 or more" end
        end
      end
      for k, c in pairs(lb.DamageLightBarData or {}) do
        if not isint(k) then errs[#errs + 1] = "lightbar.DamageLightBarData[" .. tostring(k) .. "]: the key must be an EIndianaDamageType number" end
        check_colour(c, "lightbar.DamageLightBarData[" .. tostring(k) .. "]", errs)
      end
    end
  end
  return errs
end

-- A validated file as the plain tables the rest of the mod uses: { triggers = , lightbar = } (a section
-- the file lacks is nil).
function M.to_data(t)
  local out = {}
  if t.triggers then
    local raw = { common = {}, custom = {} }
    for k, v in pairs(t.triggers.common or {}) do raw.common[#raw.common + 1] = { key = k, value = v } end
    table.sort(raw.common, function(a, b) return a.key < b.key end)
    for _, e in ipairs(t.triggers.custom or {}) do
      raw.custom[#raw.custom + 1] = { key = { StringTableID = e.StringTableID, StringID = e.StringID }, value = { MainFireProfile = e.MainFireProfile, AlternativeFireProfile = e.AlternativeFireProfile } }
    end
    out.triggers = datatables.triggers(raw)
  end
  if t.lightbar then
    local lb = t.lightbar
    local raw = { default = lb.DefaultColour, states = {}, damage = {} }
    for k, s in pairs(lb.LightBarStates or {}) do raw.states[#raw.states + 1] = { key = k, value = s } end
    table.sort(raw.states, function(a, b) return a.key < b.key end)
    for k, c in pairs(lb.DamageLightBarData or {}) do raw.damage[#raw.damage + 1] = { key = k, value = c } end
    table.sort(raw.damage, function(a, b) return a.key < b.key end)
    out.lightbar = datatables.lightbar(raw)
  end
  return out
end

return M
