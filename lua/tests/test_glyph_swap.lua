package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local gs = require("ow2ds.glyph_swap")

-- evaluation
local function obj(path, class) return { real = true, valid = true, class = class or "IconsData", path = path } end
local function holder(over)
  local h = {
    path = "IndianaUIData /Game/Data/UI.UI", is_default = false, valid = true, class = "IndianaUIData",
    xbox = { reflected = true, ptype = "ObjectProperty" }, sony = { reflected = true, ptype = "ObjectProperty" },
    xbox_value = obj("/Game/Icons/Xbox.Xbox"), sony_value = obj("/Game/Icons/Sony.Sony"),
  }
  for k, v in pairs(over or {}) do h[k] = v end
  return h
end
local book = gs.new_book()
local r = gs.evaluate(holder(), book)
H.eq(r.action, "swap", "all preconditions hold")
H.eq(gs.evaluate(holder{ valid = false }, book).action, "skip", "invalid holder")
r = gs.evaluate(holder{ xbox = { reflected = false } }, book)
H.eq(r.action, "skip", "xbox not reflected"); H.truthy(r.reason:find("XboxControllerData is not a reflected property", 1, true), "says which: " .. r.reason)
r = gs.evaluate(holder{ sony = { reflected = false } }, book)
H.eq(r.action, "skip", "sony not reflected"); H.truthy(r.reason:find("SonyControllerData is not a reflected property", 1, true), "says which: " .. r.reason)
r = gs.evaluate(holder{ xbox = { reflected = true, ptype = "StructProperty" } }, book)
H.eq(r.action, "skip", "wrong type"); H.truthy(r.reason:find("StructProperty", 1, true), "names the type")
r = gs.evaluate(holder{ sony = { reflected = true, ptype = "SoftObjectProperty" }, sony_value = { real = true, text = "/Game/Icons/Sony.Sony" } }, book)
H.eq(r.action, "stop_soft", "soft reference stops"); H.truthy(r.reason:find("/Game/Icons/Sony.Sony", 1, true), "shows what the value looks like")
H.eq(gs.evaluate(holder{ xbox = { reflected = true, ptype = "SoftObjectProperty" } }, book).action, "stop_soft", "soft xbox")
r = gs.evaluate(holder{ xbox_value = { real = false } }, book)
H.eq(r.action, "skip", "xbox value absent"); H.truthy(r.reason:find("XboxControllerData value is not a real object", 1, true), "says which: " .. r.reason)
r = gs.evaluate(holder{ sony_value = { real = false } }, book)
H.truthy(r.reason:find("SonyControllerData value is not a real object", 1, true), "sony value absent")
r = gs.evaluate(holder{ sony_value = { real = true, valid = false, path = "x" } }, book)
H.eq(r.action, "skip", "invalid sony object"); H.truthy(r.reason:find("not valid", 1, true), "invalid reason")
r = gs.evaluate(holder{ sony_value = obj("/Game/Icons/Sony.Sony", "OtherData") }, book)
H.eq(r.action, "skip", "different classes"); H.truthy(r.reason:find("IconsData") and r.reason:find("OtherData"), "names both classes")
r = gs.evaluate(holder{ xbox_value = obj("/Game/Icons/Same.Same"), sony_value = obj("/Game/Icons/Same.Same") }, book)
H.eq(r.action, "already", "identical objects"); H.truthy(r.reason:find("not by this mod", 1, true), "not ours")

-- the book remembers originals, detects its own swap, and plans a restore
book:record("IndianaUIData /Game/Data/UI.UI", { handle = "ORIG" }, "/Game/Icons/Xbox.Xbox", "/Game/Icons/Sony.Sony")
r = gs.evaluate(holder{ xbox_value = obj("/Game/Icons/Sony.Sony") }, book)
H.eq(r.action, "already", "second run sees the swap")
H.truthy(r.reason:find("swapped by this mod", 1, true), "ours")
H.eq(book:state("IndianaUIData /Game/Data/UI.UI", "/Game/Icons/Sony.Sony"), "in_place", "in place")
H.eq(book:state("IndianaUIData /Game/Data/UI.UI", "/Game/Icons/Xbox.Xbox"), "reverted", "reverted by the game")
H.eq(book:state("other", "x"), "none", "unknown holder")
local plan = book:restore_plan(function(path) return path == "IndianaUIData /Game/Data/UI.UI" and "/Game/Icons/Sony.Sony" or nil end)
H.eq(#plan, 1, "one restore")
H.eq(plan[1].original.handle, "ORIG", "restore carries the original handle")
plan = book:restore_plan(function() return "/Game/Icons/Other.Other" end)
H.eq(#plan, 0, "no restore when the value is no longer what we wrote")
book:forget("IndianaUIData /Game/Data/UI.UI")
H.eq(book:state("IndianaUIData /Game/Data/UI.UI", "x"), "none", "forgotten after restore")

-- re-apply cap
local b2 = gs.new_book()
b2:record("p", { handle = 1 }, "a", "b"); b2:record("p", { handle = 1 }, "a", "b"); b2:record("p", { handle = 1 }, "a", "b")
H.eq(b2:can_reapply("p"), false, "capped after three writes")
H.eq(gs.new_book():can_reapply("q"), true, "fresh holder")
H.eq(b2:original("p").handle, 1, "the first original is kept, not overwritten")

-- recheck timing
local t = gs.new_timer(30)
H.eq(t:due(0), true, "first check due"); H.eq(t:due(10), false, "inside the interval"); H.eq(t:due(30), true, "after 30 s"); H.eq(t:due(31), false, "reset")
H.done("glyph_swap")
