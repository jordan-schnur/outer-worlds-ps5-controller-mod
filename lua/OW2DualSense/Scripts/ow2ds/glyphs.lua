-- Investigation of how the game picks its button prompts. Read-only and only ever run
-- from the probe: the mod writes nothing to the game for glyphs until the mechanism is
-- known. Run 1 showed there is no CommonInput and no reflected EGamepadIconType; the
-- settings are OEIUserSetting objects and the glyph assets are the names below.
local logic = require("ow2ds.probe_logic")

local M = {}

-- ctx: { D = dumper, g = game helpers, budget, out = function(indent, text),
--        asset_hits = { {obj, class, name}... }, oei = { classes = {name = count}, input_objects = {...} } }
function M.report(ctx)
  local D, g, out = ctx.D, ctx.g, ctx.out
  out(0, "== glyph investigation (read-only)")

  out(0, "-- OEI classes by instance count")
  local keys = {}
  for k in pairs(ctx.oei.classes) do keys[#keys + 1] = k end
  table.sort(keys)
  if #keys == 0 then out(1, "none found") end
  for _, k in ipairs(keys) do out(1, ("%s: %d"):format(k, ctx.oei.classes[k])) end

  out(0, "-- OEI setting objects whose path or name matches " .. table.concat(logic.INPUT_WORDS, ", "))
  if #ctx.oei.input_objects == 0 then out(1, "none found") end
  for i, h in ipairs(ctx.oei.input_objects) do
    if ctx.budget:exhausted() or i > 40 then out(1, "(more omitted)"); break end
    out(1, ("%s %s"):format(h.class, h.name))
    D.object(h.obj, 2, { depth = 3, follow = false, seen = {} })
  end

  out(0, "-- loaded objects whose name contains " .. table.concat(logic.ASSET_WORDS, ", "))
  if #ctx.asset_hits == 0 then out(1, "none found") end
  for i, h in ipairs(ctx.asset_hits) do
    if ctx.budget:exhausted() or i > 60 then out(1, "(more omitted)"); break end
    out(1, ("%s %s"):format(h.class, h.name))
    D.object(h.obj, 2, { depth = 3, follow = false, seen = {}, supers = true })
  end
end

return M
