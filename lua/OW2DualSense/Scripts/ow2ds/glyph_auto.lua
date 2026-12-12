-- When to try the icon swap, and whether to write, with no UE4SS calls. The swap runs as soon as the
-- game's objects exist (menus build their icons from the Xbox data early, so late is too late), keeps
-- being checked read-only afterwards, and never fights a manual restore.
local M = {}

M.FAST_INTERVAL = 0.25   -- until the swap has landed: every poll for the first minute...
M.FAST_WINDOW = 60
M.SLOW_INTERVAL = 3      -- ...then every few seconds, without end (the object may load much later)
M.WATCH_INTERVAL = 5     -- once in place: a read-only check at a modest interval

function M.new(start)
  local A = { start = start, last = nil, done = false, suppressed = false, force = false }

  function A:interval(now)
    if self.done then return M.WATCH_INTERVAL end
    return (now - self.start < M.FAST_WINDOW) and M.FAST_INTERVAL or M.SLOW_INTERVAL
  end

  -- True when a check should run now. A level change makes the next call due at once.
  function A:due(now)
    if self.suppressed then return false end
    if self.force or self.last == nil or now - self.last >= self:interval(now) - 1e-9 then
      self.force = false
      self.last = now
      return true
    end
    return false
  end

  function A:level_changed() self.force = true end
  function A:mark_done() self.done = true end
  -- A manual restore: nothing automatic until F7 swaps again (or the game restarts, which is a new object).
  function A:suppress() self.suppressed = true end
  function A:resume() self.suppressed = false; self.force = true end

  -- action: gs.evaluate's verdict; can_write: the write cap has not been used up.
  -- Returns "apply", "in_place", "wait" (try again later), "stop" (will never be safe), "capped" or "suppressed".
  function A:decide(action, can_write)
    if self.suppressed then return "suppressed" end
    if action == "swap" then return can_write and "apply" or "capped" end
    if action == "already" then return "in_place" end
    if action == "stop_soft" then return "stop" end
    return "wait"
  end

  return A
end

return M
