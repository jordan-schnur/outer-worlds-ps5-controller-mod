package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local ga = require("ow2ds.glyph_auto")

-- retry schedule: every poll for the first minute, then every 3 s; 5 s once in place ---------------------------------------
do
  local a = ga.new(100)
  H.truthy(a:due(100), "first check is immediate")
  H.eq(a:due(100.1), false, "not again within 250 ms")
  H.truthy(a:due(100.25), "due after 250 ms")
  local n = 0
  for i = 1, 400 do if a:due(100.25 + i * 0.25) then n = n + 1 end end   -- up to t = 200.25
  -- about 238 fast checks until t=160, then one per 3 s for the remaining 40 s (13 or 14)
  H.truthy(n >= 238 + 12 and n <= 238 + 15, "fast for 60 s then every 3 s (checks=" .. n .. ")")
  local b = ga.new(0)
  b:due(500)
  H.eq(b:due(502), false, "slow phase: not due after 2 s")
  H.truthy(b:due(503), "slow phase: due after 3 s")
  b:mark_done()
  H.eq(b:due(507), false, "in place: not due after 4 s"); H.truthy(b:due(508), "in place: due after 5 s")
end

-- a level change makes the next check due at once ----------------------------------------------------------------------------
do
  local a = ga.new(0); a:mark_done(); a:due(10)
  H.eq(a:due(11), false, "watching: quiet")
  a:level_changed(); H.truthy(a:due(11.1), "level change: due at once"); H.eq(a:due(11.2), false, "only once")
end

-- manual restore suppresses until resumed ----------------------------------------------------------------------------------------
do
  local a = ga.new(0); a:due(0)
  a:suppress()
  H.eq(a:due(50), false, "suppressed: never due")
  H.eq(a:decide("swap", true), "suppressed", "suppressed: no apply even when the game put Xbox back")
  a:resume(); H.truthy(a:due(50), "resumed: due"); H.eq(a:decide("swap", true), "apply", "resumed: apply")
end

-- re-apply decision ---------------------------------------------------------------------------------------------------------------
do
  local a = ga.new(0)
  H.eq(a:decide("swap", true), "apply", "swap -> apply")
  H.eq(a:decide("swap", false), "capped", "swap with the cap used up")
  H.eq(a:decide("already", true), "in_place", "already -> in place")
  H.eq(a:decide("stop_soft", true), "stop", "soft reference -> stop")
  H.eq(a:decide("skip", true), "wait", "skip -> try again later")
end

H.done("glyph_auto")
