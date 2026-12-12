-- Our own rows in the game's Options menu (docs/settings-integration.md, Level C), and what they
-- send to the DLL. No UE4SS calls here; game.group_menu_rows reads the values.
--
-- The rows themselves come from the menu pak (tools/menu-pak.py, rows in tools/menu-pak-rows.json,
-- whose tags, ids and kinds a test holds to this table). Each row is an
-- OEI setting with a gameplay tag in our own OEIUserSetting.DualSense branch; the game keeps its
-- value in the settings subsystem and saves it in GameUserSettings.ini like its own rows.
--
-- The rule: unlike the PS5 toggles (game_settings.lua), these rows exist only when the player
-- installed our pak, so every value read is the player's own choice (or the default we shipped).
-- The first reading is sent, and after that every change. Nothing is sent when no row is found,
-- which is the case without the pak. The lines are live `set`s, never saved by the DLL: the game's
-- ini holds the choice, and ow2ds.ini keeps the player's out-of-game settings.
local M = {}

-- min, max and step must match the pak's OEIFloatSetting assets; min and max are the DLL's range
-- (docs/install.md) so a line can never be refused.
M.ROWS = {
  { tag = "OEIUserSetting.DualSense.TriggersEnabled", kind = "bool", id = "triggers.enabled", default = true },
  { tag = "OEIUserSetting.DualSense.TriggerStrength", kind = "float", id = "triggers.strength_scale", default = 1.0, min = 0, max = 1, step = 0.05 },
  { tag = "OEIUserSetting.DualSense.TriggerFeel", kind = "bool", id = "triggers.feel", default = true },
  { tag = "OEIUserSetting.DualSense.HapticsGain", kind = "float", id = "haptics.gain", default = 0.5, min = 0, max = 4, step = 0.1 },
  { tag = "OEIUserSetting.DualSense.ShotKick", kind = "bool", id = "haptics.shot_kick", default = false },
  { tag = "OEIUserSetting.DualSense.ShotKickStrength", kind = "float", id = "haptics.shot_kick_gain", default = 0.6, min = 0, max = 1, step = 0.05 },
  { tag = "OEIUserSetting.DualSense.RumbleScale", kind = "float", id = "rumble.scale", default = 1.0, min = 0, max = 2, step = 0.1 },
  { tag = "OEIUserSetting.DualSense.LightBarEnabled", kind = "bool", id = "lightbar.enabled", default = true },
  { tag = "OEIUserSetting.DualSense.LightBarBrightness", kind = "float", id = "lightbar.brightness", default = 1.0, min = 0, max = 1, step = 0.05 },
  { tag = "OEIUserSetting.DualSense.LightBarFlashing", kind = "bool", id = "lightbar.flashing", default = true },
}

local by_tag = {}
for _, r in ipairs(M.ROWS) do by_tag[r.tag] = r end
M.by_tag = by_tag

-- Floats are compared and sent at two decimals: finer than any row's step, and a float the game
-- stored as 0.30000001 must not count as a change.
local function fmt(v)
  local s = ("%.2f"):format(v):gsub("0+$", ""):gsub("%.$", "")
  if s == "-0" then s = "0" end
  return s
end

-- The `set` line for one row's value, or nil when the value is not of the row's type.
function M.line(row, v)
  if row.kind == "bool" then
    if type(v) ~= "boolean" then return nil end
    return ("set %s %s"):format(row.id, v and "yes" or "no")
  end
  if type(v) ~= "number" or v ~= v then return nil end
  if v < row.min then v = row.min elseif v > row.max then v = row.max end
  return ("set %s %s"):format(row.id, fmt(v))
end

function M.new()
  local m = { sent = {} }

  -- values: { [tag] = boolean or number }. Returns the lines to send, in row order.
  function m:observe(values)
    local lines = {}
    for _, r in ipairs(M.ROWS) do
      local l = M.line(r, values[r.tag])
      if l and self.sent[r.tag] ~= l then
        self.sent[r.tag] = l
        lines[#lines + 1] = l
      end
    end
    return lines
  end

  -- A live `set` lasts until the DLL re-reads ow2ds.ini (it does when the file changes), so the
  -- caller replays these on reconnect and after the player saves in ow2ds_tool.
  function m:replay()
    local lines = {}
    for _, r in ipairs(M.ROWS) do
      if self.sent[r.tag] then lines[#lines + 1] = self.sent[r.tag] end
    end
    return lines
  end

  return m
end

return M
