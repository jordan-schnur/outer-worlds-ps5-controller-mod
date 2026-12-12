package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local F = require("fakes")
local log = require("ow2ds.log")
local game_mod = require("ow2ds.game")
local bc_mod = require("ow2ds.breadcrumb")

local events, printed = {}, {}
local function ev(s) events[#events + 1] = s end
local function count(prefix) local n = 0; for _, e in ipairs(events) do if e:sub(1, #prefix) == prefix then n = n + 1 end end; return n end
local function index_of(prefix) for i, e in ipairs(events) do if e:sub(1, #prefix) == prefix then return i end end end
local function logged(s) for _, m in ipairs(printed) do if m:find(s, 1, true) then return true end end return false end

local HOLDER_PATH = "/Game/UI/GlobalUIData.GlobalUIData"
local icons_cls = F.class("Class /Script/Arkansas.IndianaUIControllerIconsData", {})
local function icons(name, cls) return F.object({}, { path = "IndianaUIControllerIconsData /Game/UI/ControllerIcons/" .. name .. "." .. name, cls = cls or icons_cls }) end

local function world(opts)
  opts = opts or {}
  local w = {}
  w.cls = F.class("Class /Script/Arkansas.GlobalUIData", opts.props or { { "XboxControllerData", "ObjectProperty" }, { "SonyControllerData", "ObjectProperty" }, { "PCMouseData", "ObjectProperty" } })
  w.xbox, w.sony, w.mouse = icons("XboxOneControllerIcons"), icons("SonyControllerIcons", opts.sony_cls), icons("PCMouseIcons")
  w.holder = F.object({ XboxControllerData = w.xbox, SonyControllerData = w.sony, PCMouseData = w.mouse },
    { path = "GlobalUIData " .. HOLDER_PATH, cls = w.cls, reject_writes = opts.reject_writes, on_write = function(k) ev("WRITE " .. k) end })
  w.ue = {
    StaticFindObject = function(p)
      if p == HOLDER_PATH and not opts.no_holder then return w.holder end
      if p == "/Game/UI/ControllerIcons/XboxOneControllerIcons.XboxOneControllerIcons" and not w.xbox_freed then return w.xbox end
      if p == "/Game/UI/ControllerIcons/SonyControllerIcons.SonyControllerIcons" then return w.sony end
    end,
  }
  return w
end

local files
local function open(path, mode)
  if mode == "r" then return files[path] and { close = function() end } or nil end
  local f = { buf = {} }
  files[path] = f
  function f:write(t) f.buf[#f.buf + 1] = t; ev("FILE " .. t:gsub("\n", "")); return f end
  function f:flush() ev("FLUSH") end
  function f:close() ev("CLOSE " .. path) end
  return f
end

local function make(w, clock_fn)
  files = {}
  local L = log.new{ print = function(m) printed[#printed + 1] = m end, level = "debug" }
  local g = game_mod.new{ ue = w.ue, log = L, clock = clock_fn or function() return 0 end }
  local glyphs = require("ow2ds.glyphs").new{ game = g, log = L, clock = clock_fn or function() return 0 end, open = open }
  return glyphs, g
end

-- 1. swap, flush ordering, second run, restore, toggle ------------------------------------------------------------
do
  events, printed = {}, {}
  local w = world()
  local glyphs = make(w)
  H.eq(glyphs.apply("d/", "test"), true, "swap applied")
  H.eq(count("WRITE"), 1, "exactly one write")
  H.eq(w.holder.XboxControllerData, w.sony, "Xbox data now points at the Sony data object")
  local intent = index_of("FILE info: about to write")
  local flush_after
  for i = intent or 1, #events do if events[i] == "FLUSH" then flush_after = i; break end end
  H.truthy(intent and flush_after and flush_after < index_of("WRITE"), "intent line reached the file and was flushed before the write")
  H.truthy(index_of("FILE info: wrote") > index_of("WRITE"), "result recorded after the write")
  H.truthy(files["d/ow2ds_glyphs_1.txt"], "numbered report written"); H.truthy(index_of("CLOSE d/ow2ds_glyphs_1.txt"), "closed")
  H.truthy(logged("about to write"), "intent logged"); H.truthy(logged("newly created widgets"), "widget caveat logged")
  H.truthy(logged("XboxOneControllerIcons") and logged("SonyControllerIcons"), "before and after paths logged")
  glyphs.apply("d/", "again")
  H.eq(count("WRITE"), 1, "a second run does not write"); H.truthy(logged("swapped by this mod already"), "recognises its own swap")
  H.eq(glyphs.restore("d/"), 1, "restored"); H.eq(w.holder.XboxControllerData, w.xbox, "original back"); H.eq(count("WRITE"), 2, "restore is the second write")
  H.eq(glyphs.apply("d/", "after restore"), false, "no apply while restored")
  H.eq(glyphs.toggle("d/"), true, "F7 swaps again"); H.eq(w.holder.XboxControllerData, w.sony, "swapped")
  H.eq(glyphs.toggle("d/"), 1, "F7 restores"); H.eq(w.holder.XboxControllerData, w.xbox, "restored")
end

-- 2. each failed precondition writes nothing and says which ----------------------------------------------------------
local function refused(label, opts, needle)
  events, printed = {}, {}
  local glyphs = make(world(opts))
  H.eq(glyphs.apply("d/", label), false, label .. ": nothing applied")
  H.eq(count("WRITE"), 0, label .. ": no write")
  H.truthy(logged(needle), label .. ": log says why (" .. needle .. ")")
end
refused("soft", { props = { { "XboxControllerData", "SoftObjectProperty" }, { "SonyControllerData", "SoftObjectProperty" } } }, "soft reference")
refused("wrong type", { props = { { "XboxControllerData", "StructProperty" }, { "SonyControllerData", "ObjectProperty" } } }, "not ObjectProperty")
refused("sony missing", { props = { { "XboxControllerData", "ObjectProperty" } } }, "SonyControllerData is not a reflected property")
refused("class mismatch", { sony_cls = F.class("Class /Script/Arkansas.Other", {}) }, "different classes")
refused("no holder", { no_holder = true }, "holder object is not valid")

-- 3. a write that does not read back is reported, recorded, and can be restored ------------------------------------------
do
  events, printed = {}, {}
  local w = world{ reject_writes = true }
  local glyphs = make(w)
  H.eq(glyphs.apply("d/", "rejected"), false, "read-back mismatch is a failure"); H.truthy(logged("read-back mismatch"), "logged")
end

-- 4. restore refuses when the original cannot be found again ----------------------------------------------------------------
do
  events, printed = {}, {}
  local w = world(); local glyphs = make(w)
  glyphs.apply("d/", "t"); w.xbox_freed = true
  H.eq(glyphs.restore("d/"), 0, "nothing restored"); H.eq(count("WRITE"), 1, "no restore write"); H.truthy(logged("can no longer be found"), "says why")
  H.eq(w.holder.XboxControllerData, w.sony, "left as swapped")
end

-- 5. automatic swap: quiet while the objects are missing, then swaps once; read-only watch; re-apply after a revert,
--    three writes in all; a manual restore suppresses it until F7 swaps again -------------------------------------------------
do
  events, printed = {}, {}
  local now = 0
  local w = world{ no_holder = true }
  local glyphs = make(w, function() return now end)
  for i = 1, 20 do now = i * 0.25; glyphs.auto_tick("d/") end
  H.eq(count("WRITE"), 0, "nothing to swap yet"); H.eq(next(files), nil, "no report file while the holder is missing")
  local w2 = world(); w.holder = w2.holder; w.ue.StaticFindObject = w2.ue.StaticFindObject
  now = 6; H.eq(glyphs.auto_tick("d/"), "apply", "swaps as soon as the objects exist")
  H.eq(count("WRITE"), 1, "one write"); H.eq(w2.holder.XboxControllerData, w2.sony, "swapped")
  H.truthy(logged("swap in place"), "time to swap is logged"); H.truthy(index_of("FILE info: about to write"), "intent in the report")
  local n = 0; for _, m in ipairs(printed) do if m:find("swap in place", 1, true) then n = n + 1 end end
  H.eq(n, 1, "the time is logged once")
  for t = 7, 40 do now = t; glyphs.auto_tick("d/") end
  H.eq(count("WRITE"), 1, "in place: the watch only reads")
  local reverts = 0
  for _ = 1, 6 do
    w2.holder.XboxControllerData = w2.xbox; reverts = reverts + 1
    glyphs.level_changed(); now = now + 0.1; glyphs.auto_tick("d/")
  end
  H.eq(count("WRITE") - 1 - reverts, 2, "a reverting holder is re-applied twice (three writes in all), then left alone")
  n = 0; for _, m in ipairs(printed) do if m:find("swap in place", 1, true) then n = n + 1 end end
  H.eq(n, 1, "re-applies do not log the start-up time again")
end
do
  events, printed = {}, {}
  local now = 0
  local w = world(); local glyphs = make(w, function() return now end)
  glyphs.auto_tick("d/"); H.eq(w.holder.XboxControllerData, w.sony, "swapped")
  glyphs.restore("d/"); H.eq(w.holder.XboxControllerData, w.xbox, "F7 restore")
  local writes = count("WRITE")
  for t = 1, 100 do now = t; glyphs.level_changed(); glyphs.auto_tick("d/") end
  H.eq(count("WRITE"), writes, "no automatic swap after a manual restore, even across level changes")
  glyphs.toggle("d/"); H.eq(w.holder.XboxControllerData, w.sony, "F7 swaps again")
  w.holder.XboxControllerData = w.xbox; now = 200; glyphs.auto_tick("d/")
  H.eq(w.holder.XboxControllerData, w.sony, "automatic re-apply works again after F7")
end
do
  events, printed = {}, {}
  local w = world{ props = { { "XboxControllerData", "SoftObjectProperty" }, { "SonyControllerData", "SoftObjectProperty" } } }
  local glyphs = make(w)
  H.eq(glyphs.auto_tick("d/"), "stop", "a soft reference is never written"); H.eq(count("WRITE"), 0, "no write")
end

-- 6. game.set refuses anything but a valid-object write to the one property -------------------------------------------------
do
  events, printed = {}, {}
  local w = world(); local _, g = make(w)
  local h = w.holder
  H.eq((g.set(h, "SonyControllerData", w.xbox)), false, "another property name")
  H.eq((g.set(h, "XboxControllerData", nil)), false, "nil"); H.eq((g.set(h, "XboxControllerData", "text")), false, "a string")
  H.eq((g.set(h, "XboxControllerData", F.placeholder())), false, "the placeholder")
  H.eq((g.set(h, "XboxControllerData", F.object({}, { path = "x", cls = icons_cls, invalid = true }))), false, "an invalid value")
  H.eq((g.set(F.object({}, { path = "x", cls = nil }), "XboxControllerData", w.sony)), false, "an unreflectable class")
  H.eq((g.set(F.object({}, { path = "x", cls = w.cls, invalid = true }), "XboxControllerData", w.sony)), false, "an invalid object")
  local cdo = F.object({ XboxControllerData = w.xbox }, { path = "GlobalUIData /Script/Arkansas.Default__GlobalUIData", cls = w.cls })
  H.eq((g.set(cdo, "XboxControllerData", w.sony)), false, "a default object, always")
  H.eq(count("WRITE"), 0, "none of those wrote")
end

-- 7. the source contains exactly one assignment to a game object --------------------------------------------------------------
do
  local root = (arg[0]:match("^(.*)[/\\]") or ".") .. "/../OW2DualSense/Scripts"
  local list = { "main.lua", "ow2ds/game.lua", "ow2ds/glyphs.lua", "ow2ds/probe.lua", "ow2ds/glyph_swap.lua", "ow2ds/state.lua", "ow2ds/pipe.lua", "ow2ds/breadcrumb.lua", "ow2ds/datatables.lua" }
  local found = 0
  for _, f in ipairs(list) do
    local h = io.open(root .. "/" .. f, "r"); local src = h:read("a"); h:close()
    H.eq(src:find("SetPropertyValue", 1, true), nil, f .. " has no SetPropertyValue")
    for _ in src:gmatch("%f[%w_]o%[name%]%s*=[^=]") do found = found + 1 end
  end
  H.eq(found, 1, "one assignment to a game object in the whole mod, in game.set")
end

H.done("glyphs")
