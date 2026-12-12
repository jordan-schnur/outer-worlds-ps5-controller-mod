-- Tries to switch button prompts to the PlayStation set. Every strategy is a guess
-- built from recon names, so each is logged with what it found and did. Stops at the
-- first strategy whose change reads back as applied.
local names = require("ow2ds.names")

local M = {}

-- EGamepadIconType lists XBOX then PS5 in the recon; the number is unverified.
M.PS5_VALUE = 1

function M.new(env)
  local g, log = env.game, env.log
  local self = {}

  -- Setting through the property then reading it back is the only proof available.
  local function try_set(obj, label)
    local cls = g.safe("GetFullName", function() return obj:GetFullName() end) or "?"
    local can = g.prop(obj, names.recon.glyph.can_change_prop)
    log.info(("glyphs: %s: %s has %s=%s"):format(label, cls, names.recon.glyph.can_change_prop, tostring(can)))
    if can == nil then return false end
    for _, p in ipairs(names.guess.glyph_type_props) do
      local before = g.prop(obj, p)
      if before ~= nil then
        g.safe("set " .. p, function() obj[p] = M.PS5_VALUE end)
        local after = g.prop(obj, p)
        log.info(("glyphs: %s: %s.%s %s -> %s"):format(label, cls, p, tostring(before), tostring(after)))
        if after == M.PS5_VALUE then return true end
      end
    end
    return false
  end

  local strategies = {
    { "icon-type property on glyph/settings objects", function()
      for _, class in ipairs(names.guess.glyph_classes) do
        for _, obj in ipairs(g.find_all(class)) do
          if g.valid(obj) and try_set(obj, class) then return true end
        end
      end
      return false
    end },
    { "CommonUI SetGamepadInputType", function()
      if self.commonui_tried then return false end
      local sub = g.find_first(names.guess.commonui_class)
      if not sub then log.info("glyphs: no " .. names.guess.commonui_class .. " instance"); return false end
      self.commonui_tried = true  -- it writes to the game with no read-back, so never repeat it
      local ok = g.safe("SetGamepadInputType", function() sub:SetGamepadInputType(FName and FName("PS5") or "PS5") return true end)
      log.info("glyphs: SetGamepadInputType called: " .. tostring(ok) .. " (cannot be read back)")
      return false -- no read-back, so not counted as success; later strategies still run
    end },
    { "HotkeyIcons setting tag", function()
      -- No known API for writing a tag-keyed setting; log the tag so the probe output can be matched to it.
      log.info("glyphs: setting tag " .. names.recon.glyph.setting_tag .. " has no write strategy yet; see probe report")
      return false
    end },
  }

  function self.apply()
    for i, s in ipairs(strategies) do
      log.info(("glyphs: strategy %d: %s"):format(i, s[1]))
      local ok, res = pcall(s[2])
      if not ok then log.warn("glyphs: strategy " .. i .. " raised: " .. tostring(res))
      elseif res then log.info("glyphs: strategy " .. i .. " applied"); return true end
    end
    log.warn("glyphs: no strategy applied; PlayStation prompts are not enabled")
    return false
  end

  return self
end

return M
