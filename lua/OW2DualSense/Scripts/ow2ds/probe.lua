-- Writes a text report of what the game really exposes, so the next pass can replace
-- guessed names. Safe on a build where none of the names exist: every lookup is pcall'd
-- and a miss is a line in the report.
local names = require("ow2ds.names")

local M = {}

function M.new(env)
  local g, log, ue = env.game, env.log, env.ue or {}
  local self = {}

  local function describe(o)
    return tostring(g.safe("GetFullName", function() return o:GetFullName() end) or o)
  end

  local function value_text(v, depth)
    local t = type(v)
    if t == "number" or t == "boolean" or t == "string" or t == "nil" then return tostring(v) end
    if depth > 0 then
      local items = {}
      local ok = pcall(function()
        v:ForEach(function(k, e) items[#items + 1] = "[" .. tostring(g.unwrap(k)) .. "]=" .. value_text(g.unwrap(e), depth - 1); if #items >= 40 then return true end end)
      end)
      if ok and #items > 0 then return "{" .. table.concat(items, ", ") .. "}" end
    end
    return describe(v)
  end

  local function members(cls, out)
    if cls == nil then return end
    pcall(function()
      cls:ForEachProperty(function(p) out[#out + 1] = "    property " .. describe(p) end)
    end)
    pcall(function()
      cls:ForEachFunction(function(f) out[#out + 1] = "    function " .. describe(f) end)
    end)
  end

  local function dump_values(obj, out)
    local cls = g.safe("GetClass", function() return obj:GetClass() end)
    if cls == nil then return end
    pcall(function()
      cls:ForEachProperty(function(p)
        local pname = g.safe("prop name", function() return p:GetFName():ToString() end)
        if pname then out[#out + 1] = "    " .. pname .. " = " .. value_text(g.prop(obj, pname), 2) end
      end)
    end)
  end

  function self.run(path)
    local out = { "OW2DualSense probe report", "" }
    for _, class in ipairs(names.probe_classes) do
      out[#out + 1] = "== " .. class
      local inst = g.find_first(class)
      out[#out + 1] = "  instance: " .. (inst and describe(inst) or "none")
      local cls
      if inst then cls = g.safe("GetClass", function() return inst:GetClass() end) end
      if not cls and type(ue.StaticFindObject) == "function" then
        for _, pkg in ipairs{ "ArkansasAdaptiveTriggers", "D11AdaptiveTriggers", "ArkansasLightBar", "D11DualSenseLightBar", "Engine", "CommonInput" } do
          cls = g.safe("StaticFindObject", ue.StaticFindObject, "/Script/" .. pkg .. "." .. class)
          if g.valid(cls) then out[#out + 1] = "  class: " .. describe(cls); break end
          cls = nil
        end
      end
      if cls then members(cls, out) else out[#out + 1] = "  class: not found" end
      if inst then out[#out + 1] = "  values:"; dump_values(inst, out) end
    end

    out[#out + 1] = ""
    out[#out + 1] = "== enums (does the type exist; values are read from the class members above or the game's own docs)"
    for _, e in ipairs(names.probe_enums) do
      local found
      if type(ue.StaticFindObject) == "function" then
        for _, pkg in ipairs{ "ArkansasAdaptiveTriggers", "D11AdaptiveTriggers", "ArkansasLightBar", "D11DualSenseLightBar" } do
          local o = g.safe("StaticFindObject", ue.StaticFindObject, "/Script/" .. pkg .. "." .. e)
          if g.valid(o) then found = describe(o); break end
        end
      end
      out[#out + 1] = "  " .. e .. ": " .. (found or "not found")
    end

    for _, class in ipairs{ names.recon.trigger_data_asset, names.recon.lightbar_data } do
      out[#out + 1] = ""
      out[#out + 1] = "== data assets of class " .. class
      local all = g.find_all(class)
      if #all == 0 then out[#out + 1] = "  none" end
      for _, o in ipairs(all) do
        out[#out + 1] = "  " .. describe(o)
        dump_values(o, out)
      end
    end

    local text = table.concat(out, "\n") .. "\n"
    local f, err = (env.open or io.open)(path, "w")
    if not f then log.warn("probe: cannot write " .. tostring(path) .. ": " .. tostring(err)); return false end
    pcall(f.write, f, text)
    pcall(f.close, f)
    log.info("probe: report written to " .. path)
    return true
  end

  return self
end

return M
