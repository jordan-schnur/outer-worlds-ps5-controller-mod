package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local gs = require("ow2ds.game_settings")

-- The first reading is only a baseline: on PC the ini stores the PS5 rows as False whether or not
-- the player ever touched them, so a first False says nothing about what the player wants.
local m = gs.new()
local out = m:observe{ rumble = true, triggers = false, lightbar = false }
H.eq(#out.lines, 0, "the first reading sends nothing")
H.eq(#out.baseline, 3, "all three baselines are reported")
out = m:observe{ rumble = true, triggers = false, lightbar = false }
H.eq(#out.lines, 0, "an unchanged reading sends nothing")
H.eq(#out.baseline, 0, "baselines are reported once")

-- A change is the player's own choice: from then on that toggle is mirrored, both ways.
out = m:observe{ rumble = true, triggers = true, lightbar = false }
H.list_eq(out.lines, { "set game.adaptive_triggers yes" }, "turning a row on mirrors it")
H.list_eq(out.started, { "triggers" }, "the change is reported")
H.all_valid(out.lines, "mirror")
out = m:observe{ rumble = true, triggers = false, lightbar = false }
H.list_eq(out.lines, { "set game.adaptive_triggers no" }, "and back off is mirrored too")
H.eq(#out.started, 0, "following starts once")
out = m:observe{ rumble = false, triggers = false, lightbar = true }
H.list_eq(out.lines, { "set game.rumble no", "set game.lightbar yes" }, "each toggle on its own")
H.all_valid(out.lines, "mirror")

-- Missing readings (a denied or failed step) change nothing.
out = m:observe{ rumble = nil, triggers = "x" }
H.eq(#out.lines, 0, "unreadable values are skipped")

-- A reconnected DLL starts from yes for every [game] key: the followed values are sent again.
H.list_eq(m:replay(), { "set game.rumble no", "set game.adaptive_triggers no", "set game.lightbar yes" }, "replay sends what is followed")
H.eq(#gs.new():replay(), 0, "nothing followed, nothing replayed")

-- A baseline that arrives late (first read failed) is still only a baseline.
local m2 = gs.new()
m2:observe{ rumble = true }
out = m2:observe{ rumble = true, lightbar = false }
H.eq(#out.lines, 0, "a late first reading is a baseline")

H.done("game_settings")
