-- The game's own controller toggles (Options > Controls > controller), mirrored to the DLL as its
-- [game] settings, with no UE4SS calls. Off by default: config.lua's game_settings flag.
--
-- The rule: the first value read in a session is a baseline and is not sent. On PC the game's ini
-- stores the adaptive trigger and light bar rows as False even for a player who never opened the
-- menu, so a False read at start cannot be told apart from a deliberate "off". A value that
-- differs from the baseline can only come from the player changing the row, so from that moment
-- the toggle is followed, both ways, for the rest of the session.
local M = {}

M.TOGGLES = {
  { field = "rumble", id = "game.rumble" },
  { field = "triggers", id = "game.adaptive_triggers" },
  { field = "lightbar", id = "game.lightbar" },
}

function M.new()
  local m = { baseline = {}, follow = {}, sent = {} }

  -- readings: { rumble, triggers, lightbar } booleans, any of them missing.
  -- Returns { lines = protocol lines, baseline = fields first seen, started = fields now followed }.
  function m:observe(readings)
    local out = { lines = {}, baseline = {}, started = {} }
    for _, t in ipairs(M.TOGGLES) do
      local v = readings[t.field]
      if type(v) == "boolean" then
        if self.baseline[t.field] == nil then
          self.baseline[t.field] = v
          out.baseline[#out.baseline + 1] = t.field
        elseif v ~= self.baseline[t.field] and not self.follow[t.field] then
          self.follow[t.field] = true
          out.started[#out.started + 1] = t.field
        end
        if self.follow[t.field] and self.sent[t.field] ~= v then
          self.sent[t.field] = v
          out.lines[#out.lines + 1] = ("set %s %s"):format(t.id, v and "yes" or "no")
        end
      end
    end
    return out
  end

  function m:replay()
    local lines = {}
    for _, t in ipairs(M.TOGGLES) do
      local v = self.sent[t.field]
      if v ~= nil then lines[#lines + 1] = ("set %s %s"):format(t.id, v and "yes" or "no") end
    end
    return lines
  end

  return m
end

return M
