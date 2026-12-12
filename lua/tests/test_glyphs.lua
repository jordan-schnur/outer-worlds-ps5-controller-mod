package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local F = require("fakes")
local log = require("ow2ds.log")
local game_mod = require("ow2ds.game")

local events, printed = {}, {}
local function ev(s) events[#events + 1] = s end
local function count(prefix) local n = 0; for _, e in ipairs(events) do if e:sub(1, #prefix) == prefix then n = n + 1 end end; return n end
local function index_of(prefix) for i, e in ipairs(events) do if e:sub(1, #prefix) == prefix then return i end end end

local TARGET_PROPS = { { "XboxControllerData", "ObjectProperty" }, { "SonyControllerData", "ObjectProperty" } }
local icons_cls = F.class("BlueprintGeneratedClass /Game/UI/Icons.Icons_C", { { "Brush", "StructProperty" } })
local function icons(name, cls) return F.object({ Brush = 1 }, { path = "Icons_C /Game/UI/" .. name .. "." .. name, cls = cls or icons_cls }) end

-- A world: one holder class, its instances, optional default object.
local function world(opts)
  opts = opts or {}
  local w = { events = events }
  w.holder_cls = F.class("BlueprintGeneratedClass /Game/UI/Data.Data_C", opts.props or TARGET_PROPS)
  w.xbox, w.sony = icons("Xbox"), icons("Sony", opts.sony_cls)
  local function holder(path, valid)
    return F.object({ XboxControllerData = w.xbox, SonyControllerData = w.sony }, {
      path = path, cls = w.holder_cls, invalid = valid == false, reject_writes = opts.reject_writes,
      on_write = function(k, v) ev("WRITE " .. k) end,
    })
  end
  w.instances = {}
  if not opts.no_instance then w.instances[1] = holder("Data_C /Game/UI/Data.Data_C_1") end
  if opts.default then w.cdo = holder("Data_C /Game/UI/Data.Default__Data_C") end
  w.ue = {
    FindAllOf = function(c) if c == "Data_C" then return w.instances end return {} end,
    FindFirstOf = function() end,
    StaticFindObject = function(p)
      if p == "/Game/UI/Data.Default__Data_C" then return w.cdo end
      if p == "/Game/UI/Xbox.Xbox" and not w.xbox_freed then return w.xbox end
      if p == "/Game/UI/Sony.Sony" then return w.sony end
    end,
    ForEachUObject = function(cb)
      cb(w.holder_cls, 0, 1)
      cb(icons_cls, 0, 2)
      for i, o in ipairs(w.instances) do cb(o, 0, 10 + i) end
    end,
  }
  return w
end

local function files_env()
  local files = {}
  local open = function(path, mode)
    if mode == "r" then return files[path] and { close = function() end } or nil end
    local f = { buf = {} }
    files[path] = f
    function f:write(t) f.buf[#f.buf + 1] = t; ev("FILE " .. t:gsub("\n", "")); return f end
    function f:flush() ev("FLUSH") end
    function f:close() ev("CLOSE " .. path) end
    return f
  end
  return files, open
end

local function make(w, clock_fn)
  local files, open = files_env()
  local L = log.new{ print = function(m) printed[#printed + 1] = m end, level = "debug" }
  local g = game_mod.new{ ue = w.ue, log = L, clock = clock_fn or function() return 0 end }
  local glyphs = require("ow2ds.glyphs").new{ game = g, log = L, ue = w.ue, clock = clock_fn or function() return 0 end, open = open }
  return glyphs, files, g
end
local function logged(s) for _, m in ipairs(printed) do if m:find(s, 1, true) then return true end end return false end

-- 1. swap: written once, read back, intent flushed to disk before the write
do
  events, printed = {}, {}
  local w = world()
  local glyphs, files = make(w)
  H.eq(glyphs.apply("d/", "test"), true, "swap applied")
  H.eq(count("WRITE"), 1, "exactly one write")
  H.eq(w.instances[1].XboxControllerData, w.sony, "Xbox data now points at the Sony data object")
  local intent = index_of("FILE info: about to write")
  local flush_after = nil
  for i = intent or 1, #events do if events[i] == "FLUSH" then flush_after = i; break end end
  H.truthy(intent and flush_after and flush_after < index_of("WRITE"), "intent line reached the file and was flushed before the write")
  H.truthy(index_of("FILE info: wrote") > index_of("WRITE"), "result recorded after the write")
  H.truthy(files["d/ow2ds_glyphs_1.txt"], "numbered report written")
  H.truthy(index_of("CLOSE d/ow2ds_glyphs_1.txt"), "report closed")
  H.truthy(logged("about to write"), "intent logged")
  H.truthy(logged("newly created widgets"), "widget refresh caveat logged")
  H.truthy(logged("/Game/UI/Xbox.Xbox") and logged("/Game/UI/Sony.Sony"), "before and after paths logged")

  -- 2. a second run sees the swap and writes nothing
  glyphs.apply("d/", "again")
  H.eq(count("WRITE"), 1, "second run does not write")
  H.truthy(logged("swapped by this mod already"), "recognises its own swap")
  H.truthy(files["d/ow2ds_glyphs_2.txt"], "second report is numbered 2")

  -- 3. restore puts the original back; toggle swaps again
  H.eq(glyphs.restore("d/"), 1, "one holder restored")
  H.eq(w.instances[1].XboxControllerData, w.xbox, "original restored")
  H.eq(count("WRITE"), 2, "restore is the second write")
  H.eq(glyphs.apply("d/", "after restore"), false, "no apply while restored")
  H.eq(glyphs.toggle("d/"), true, "F7 again swaps")
  H.eq(w.instances[1].XboxControllerData, w.sony, "swapped again")
  H.eq(glyphs.toggle("d/"), 1, "F7 restores")
  H.eq(w.instances[1].XboxControllerData, w.xbox, "restored again")
end

-- 3b. restore refuses when the original can no longer be found (freed once nothing pointed at it)
do
  events, printed = {}, {}
  local w = world()
  local glyphs = make(w)
  glyphs.apply("d/", "t")
  w.xbox_freed = true
  H.eq(glyphs.restore("d/"), 0, "nothing restored")
  H.eq(count("WRITE"), 1, "no restore write")
  H.truthy(logged("can no longer be found"), "says why")
  H.eq(w.instances[1].XboxControllerData, w.sony, "still swapped, untouched")
end

-- 3c. a failed read-back is still recorded, so it is capped and can be restored
do
  events, printed = {}, {}
  local w = world{ reject_writes = true }
  local now = 0
  local glyphs = make(w, function() return now end)
  glyphs.apply("d/", "t")
  H.eq(count("WRITE"), 1, "one write attempted")
  H.truthy(logged("read-back mismatch"), "mismatch logged")
end

-- 4. preconditions: each failure writes nothing and says which
local function refused(label, opts, needle)
  events, printed = {}, {}
  local w = world(opts)
  local glyphs = make(w)
  H.eq(glyphs.apply("d/", label), false, label .. ": nothing applied")
  H.eq(count("WRITE"), 0, label .. ": no write")
  H.truthy(logged(needle), label .. ": log says why (" .. needle .. ")")
end
refused("soft", { props = { { "XboxControllerData", "SoftObjectProperty" }, { "SonyControllerData", "SoftObjectProperty" } } }, "soft reference")
refused("wrong type", { props = { { "XboxControllerData", "StructProperty" }, { "SonyControllerData", "ObjectProperty" } } }, "not ObjectProperty")
refused("sony missing", { props = { { "XboxControllerData", "ObjectProperty" } } }, "SonyControllerData is not a reflected property")
refused("class mismatch", { sony_cls = F.class("BlueprintGeneratedClass /Game/UI/Other.Other_C", {}) }, "different classes")
refused("no holder", { no_instance = true }, "0 holder object(s)")

-- 5. defaults: only used when nothing else holds the properties
do
  events, printed = {}, {}
  local w = world{ default = true }
  local glyphs = make(w)
  glyphs.apply("d/", "instance and default")
  H.eq(count("WRITE"), 1, "one write when an instance and a default object exist")
  H.eq(w.cdo.XboxControllerData, w.xbox, "the default object is untouched")
  events, printed = {}, {}
  w = world{ default = true, no_instance = true }
  glyphs = make(w)
  glyphs.apply("d/", "default only")
  H.eq(count("WRITE"), 1, "default object written when it is the only holder")
  H.eq(w.cdo.XboxControllerData, w.sony, "swapped on the default object")
end

-- 6. a write that does not read back as intended is reported and not recorded
do
  events, printed = {}, {}
  local w = world{ reject_writes = true }
  local glyphs = make(w)
  H.eq(glyphs.apply("d/", "rejected"), false, "read-back mismatch is a failure")
  H.truthy(logged("read-back mismatch"), "mismatch logged")
  H.eq(glyphs.restore("d/"), 0, "nothing to restore")
end

-- 7. re-check: every 30 s, read-only unless a new holder appears
do
  events, printed = {}, {}
  local now = 0
  local w = world()
  local glyphs = make(w, function() return now end)
  glyphs.apply("d/", "first")
  H.eq(count("WRITE"), 1, "initial write")
  now = 5; glyphs.recheck("d/"); now = 10; glyphs.recheck("d/")
  H.eq(count("WRITE"), 1, "re-check at 5 and 10 s does nothing (and the first check at t=5 is consumed)")
  now = 36; glyphs.recheck("d/")
  H.eq(count("WRITE"), 1, "in place: no write")
  local holder2 = F.object({ XboxControllerData = w.xbox, SonyControllerData = w.sony }, { path = "Data_C /Game/UI/Data.Data_C_2", cls = w.holder_cls, on_write = function() ev("WRITE x") end })
  w.instances[2] = holder2
  now = 67; glyphs.recheck("d/")
  H.eq(count("WRITE"), 2, "a new holder object is swapped under the same preconditions")
  H.eq(holder2.XboxControllerData, w.sony, "new holder swapped")
  -- the game reverts the first one: re-applied, but capped at three writes in all
  for round = 1, 6 do
    w.instances[1].XboxControllerData = w.xbox
    now = now + 31; glyphs.recheck("d/")
  end
  local mod_writes = count("WRITE") - 2 - 6  -- minus the first two writes and the six reverts this test makes itself
H.eq(mod_writes, 2, "a reverting holder is re-applied twice, three writes in all, then left alone")
end

-- 7b. holders that were skipped are not "new": re-check does not re-run apply for them forever
do
  events, printed = {}, {}
  local now = 0
  local w = world()
  local skipped = F.object({ XboxControllerData = w.xbox, SonyControllerData = icons("Other", F.class("BlueprintGeneratedClass /Game/UI/Other.Other_C", {})) },
    { path = "Data_C /Game/UI/Data.Data_C_9", cls = w.holder_cls, on_write = function() ev("WRITE skipped") end })
  w.instances[2] = skipped
  local glyphs = make(w, function() return now end)
  glyphs.apply("d/", "first")
  H.eq(count("WRITE"), 1, "only the eligible holder written")
  local reports = 0
  for round = 1, 10 do now = now + 31; glyphs.recheck("d/") end
  H.eq(count("WRITE"), 1, "re-check never rewrites or writes the skipped holder")
  H.truthy(not logged("a new or reverted icon data holder appeared"), "no repeated re-apply for a holder that was evaluated")
end

-- 8. game.set refuses anything but a valid object write to the one property
do
  local w = world()
  local _, _, g = make(w)
  local h = w.instances[1]
  H.eq((g.set(h, "SonyControllerData", w.xbox)), false, "refuses another property name")
  H.eq((g.set(h, "XboxControllerData", nil)), false, "refuses nil")
  H.eq((g.set(h, "XboxControllerData", "text")), false, "refuses a string")
  H.eq((g.set(h, "XboxControllerData", F.placeholder())), false, "refuses the placeholder")
  H.eq((g.set(h, "XboxControllerData", F.object({}, { path = "x", cls = icons_cls, invalid = true }))), false, "refuses an invalid value")
  H.eq((g.set(F.object({}, { path = "x", cls = nil }), "XboxControllerData", w.sony)), false, "refuses an unreflectable class")
  local dead = F.object({}, { path = "x", cls = w.holder_cls, invalid = true })
  H.eq((g.set(dead, "XboxControllerData", w.sony)), false, "refuses an invalid object")
  local w2 = world{ default = true }; local _, _, g2 = make(w2)
  H.eq((g2.set(w2.cdo, "XboxControllerData", w2.sony)), false, "refuses a default object by default")
  H.eq((g2.set(w2.cdo, "XboxControllerData", w2.sony, { allow_default = true })), true, "writes it when told it is the only holder")
end

-- 9. the source has exactly one assignment to a game object
do
  local root = (arg[0]:match("^(.*)[/\\]") or ".") .. "/../OW2DualSense/Scripts"
  local files = { "main.lua", "ow2ds/game.lua", "ow2ds/glyphs.lua", "ow2ds/probe.lua", "ow2ds/dump.lua", "ow2ds/glyph_swap.lua", "ow2ds/state.lua", "ow2ds/pipe.lua" }
  local writes_found = 0
  for _, f in ipairs(files) do
    local h = io.open(root .. "/" .. f, "r"); local src = h:read("a"); h:close()
    H.eq(src:find("SetPropertyValue", 1, true), nil, f .. " has no SetPropertyValue")
    for _ in src:gmatch("%f[%w_]o%[name%]%s*=[^=]") do writes_found = writes_found + 1 end
    for _ in src:gmatch("%f[%w_]obj%[[^%]]+%]%s*=[^=]") do writes_found = writes_found + 1 end
  end
  H.eq(writes_found, 1, "one object assignment in the whole mod, in game.set")
end

-- 10. the probe dumps holders, the icon data they reference, IndianaUIControllerIconsData and Ps5ButtonReplacement holders, writing nothing
do
  events, printed = {}, {}
  local w = world{ default = true }
  local ps5_cls = F.class("WidgetBlueprintGeneratedClass /Game/UI/Pad.Pad_C", { { "Ps5ButtonReplacement", "ObjectProperty" }, { "CurrentGamepadTexture", "ObjectProperty" } })
  local pad = F.object({ Ps5ButtonReplacement = 5, CurrentGamepadTexture = 6 }, { path = "Pad_C /Game/UI/Pad.Pad_C_7", cls = ps5_cls, on_write = function() ev("WRITE pad") end })
  local indiana = F.object({ Brush = 3 }, { path = "IndianaUIControllerIconsData /Game/UI/Icons.Icons_1", cls = F.class("Class /Script/Indiana.IndianaUIControllerIconsData", { { "Brush", "IntProperty" } }) })
  local base_find = w.ue.FindAllOf
  w.ue.FindAllOf = function(c)
    if c == "Pad_C" then return { pad } end
    if c == "IndianaUIControllerIconsData" then return { indiana } end
    return base_find(c)
  end
  local base_each = w.ue.ForEachUObject
  w.ue.ForEachUObject = function(cb) base_each(cb); cb(ps5_cls, 0, 99) end
  local glyphs, _, g = make(w)
  local files, open = files_env()
  local probe = require("ow2ds.probe").new{ game = g, log = log.new{ print = function() end, level = "debug" }, ue = w.ue, open = open, glyphs = glyphs }
  local path = probe.run("r/ow2ds_probe.txt", "test")
  local text = table.concat(files[path].buf)
  H.truthy(text:find("BlueprintGeneratedClass /Game/UI/Data.Data_C  [SonyControllerData:ObjectProperty, XboxControllerData:ObjectProperty]", 1, true), "class declaring the properties, found by walking classes")
  H.truthy(text:find("Data_C /Game/UI/Data.Data_C_1", 1, true) and text:find("Default__Data_C", 1, true), "instance and default object listed")
  H.truthy(text:find("class chain: ", 1, true), "class chain")
  H.truthy(text:find("XboxControllerData (ObjectProperty) = Icons_C /Game/UI/Xbox.Xbox", 1, true), "Xbox value path")
  H.truthy(text:find("SonyControllerData (ObjectProperty) = Icons_C /Game/UI/Sony.Sony", 1, true), "Sony value path")
  H.truthy(text:find("full property dump of XboxControllerData object", 1, true) and text:find("Brush = 1", 1, true), "referenced objects dumped in full")
  H.truthy(text:find("Ps5ButtonReplacement holder, full property dump", 1, true) and text:find("CurrentGamepadTexture = 6", 1, true), "Ps5ButtonReplacement holders dumped")
  H.truthy(text:find("IndianaUIControllerIconsData /Game/UI/Icons.Icons_1", 1, true), "IndianaUIControllerIconsData instances dumped")
  H.eq(count("WRITE"), 0, "the probe writes nothing")
end

H.done("glyphs")
