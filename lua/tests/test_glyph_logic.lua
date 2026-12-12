package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local logic = require("ow2ds.glyph_logic")

-- discovery: only Sony-looking controller data contributes names, in the order found
H.list_eq(logic.discover{
  { path = "/Game/UI/XboxOneControllerIcons.XboxOneControllerIcons_C", name = "XboxOne" },
  { path = "/Game/UI/SonyControllerIcons.SonyControllerIcons_C", name = "PS5Pad" },
  { path = "Default__Foo_PlayStation", name = "PSX" },
  { path = "/Game/UI/SonyControllerIcons.SonyControllerIcons_C", name = "PS5Pad" },
  { path = "x/Sony", name = "" },
  { path = "x/Sony", name = nil },
}, { "PS5Pad", "PSX" }, "discover keeps Sony names, drops Xbox, blanks and repeats")

H.list_eq(logic.candidates({ "PS5Pad", "PS5" }, { "PS5", "PlayStation", "DualSense" }), { "PS5Pad", "PS5", "PlayStation", "DualSense" }, "discovered first, deduped, then defaults")
H.list_eq(logic.candidates({}, { "PS5", "Sony" }), { "PS5", "Sony" }, "defaults only")

-- a fake engine: accepts only names in `accepts`, optionally ignores everything
local function engine(start, accepts, ignore_all)
  local e = { name = start, sets = {} }
  e.io = {
    get = function() return e.name end,
    set = function(n)
      e.sets[#e.sets + 1] = n
      if not ignore_all and accepts[n] then e.name = n end
      return true
    end,
  }
  return e
end

local e = engine("Generic", { DualSense = true, PS5 = true, Generic = true })
local r = logic.try_switch(e.io, { "PS5Pad", "PS5", "DualSense" })
H.eq(r.ok, true, "switch succeeds")
H.eq(r.name, "PS5", "first candidate that reads back wins")
H.list_eq(e.sets, { "PS5Pad", "PS5" }, "stops at first success, in order")
H.eq(r.before, "Generic", "before recorded")

e = engine("Generic", {}, true)
r = logic.try_switch(e.io, { "PS5", "Sony" })
H.eq(r.ok, false, "refused")
H.eq(e.name, "Generic", "original name stays")
H.list_eq(e.sets, { "PS5", "Sony" }, "nothing changed, so nothing to restore")
H.list_eq(r.tried, { "PS5", "Sony" }, "tried list")

-- engine that stuck on a wrong name must be restored
e = engine("Generic", { PS5 = true, Generic = true })
e.io.set = (function(orig) return function(n) orig(n); if n == "Sony" then e.name = "Weird" end return true end end)(e.io.set)
r = logic.try_switch(e.io, { "Sony" })
H.eq(r.ok, false, "wrong read-back is not success")
H.eq(e.name, "Generic", "restored after a wrong read-back")
H.eq(r.restored, true, "restore reported")

-- no read access / no candidates / raising set
r = logic.try_switch({ get = function() return nil end, set = function() return true end }, { "PS5" })
H.eq(r.ok, false, "no readable name means no proof of success")
H.list_eq(logic.try_switch({ get = function() return "G" end, set = function() end }, {}).tried, {}, "no candidates")
r = logic.try_switch({ get = function() return "G" end, set = function() error("nope") end }, { "PS5" })
H.eq(r.ok, false, "raising set does not raise")
H.eq(r.errors > 0, true, "set errors counted")

-- already Sony: no calls
e = engine("PS5", { PS5 = true })
r = logic.try_switch(e.io, { "PS5", "DualSense" })
H.eq(r.ok, true, "already set counts as success")
H.eq(#e.sets, 0, "and makes no calls")

-- gate: only re-apply when the name is no longer the applied one, rate limited
local g = logic.new_gate{ interval = 5, refused_interval = 60 }
H.eq(g:due(0, "Generic", "inst1"), true, "first apply is due")
g:record(0, "inst1", { ok = true, name = "PS5" })
H.eq(g:due(1, "PS5", "inst1"), false, "still Sony: not due")
H.eq(g:due(2, "Generic", "inst1"), false, "reverted but inside the rate limit")
H.eq(g:due(5, "Generic", "inst1"), true, "reverted, after the limit")
g:record(5, "inst1", { ok = true, name = "PS5" })
H.eq(g:due(6, "Generic", "inst2"), false, "new instance still inside the limit")
H.eq(g:due(10, "Generic", "inst2"), true, "new instance after the limit")
H.eq(g:due(10, "PS5", "inst2"), false, "new instance already Sony")

-- refusal backs off, unless the instance changes
g = logic.new_gate{ interval = 5, refused_interval = 60 }
g:record(0, "inst1", { ok = false })
H.eq(g:due(10, "Generic", "inst1"), false, "refused: backs off")
H.eq(g:due(59, "Generic", "inst1"), false, "refused: still backing off")
H.eq(g:due(60, "Generic", "inst1"), true, "refused: retries after the long interval")
H.eq(g:due(10, "Generic", "inst2"), true, "refused, but a new instance retries after the short interval")
H.eq(g:due(3, "Generic", "inst2"), false, "short interval still applies")
H.done("glyph_logic")
