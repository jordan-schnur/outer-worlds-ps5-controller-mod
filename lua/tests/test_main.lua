package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")

local MAIN = (arg[0]:match("^(.*)[/\\]") or ".") .. "/../OW2DualSense/Scripts/main.lua"
local real_open, real_print = io.open, print
local GLOBALS = { "FindFirstOf", "FindAllOf", "StaticFindObject", "LoadAsset", "ForEachUObject", "RegisterHook", "NotifyOnNewObject", "LoopAsync",
  "ExecuteInGameThread", "ExecuteWithDelay", "RegisterKeyBind", "RegisterConsoleCommandHandler", "Key" }

-- Runs main.lua with the given UE4SS stubs. Returns what was printed, written to the
-- pipe, how often the pipe was opened, and the registered loop callback.
local function run(stubs, opts)
  opts = opts or {}
  local env = { printed = {}, written = {}, opens = 0, delayed = {}, files = {} }
  for _, n in ipairs(GLOBALS) do _G[n] = nil end
  _G.print = function(s) env.printed[#env.printed + 1] = s end
  for k, v in pairs(stubs) do _G[k] = v or nil end
  if not stubs.LoopAsync and stubs.LoopAsync ~= false then _G.LoopAsync = function(ms, cb) env.loop = cb end end
  if not stubs.ExecuteInGameThread then _G.ExecuteInGameThread = function(f) f() end end
  _G.ExecuteWithDelay = function(ms, f) env.delayed[#env.delayed + 1] = f end
  io.open = function(path, mode)
    if path == "\\\\.\\pipe\\ow2ds" then
      env.opens = env.opens + 1
      if opts.no_pipe then return nil, "absent" end
      return {
        write = function(self, s) env.written[#env.written + 1] = s; return self end,
        flush = function() return true end, close = function() end, setvbuf = function() return true end,
      }
    end
    if path:find("ow2ds_probe", 1, true) or path:find("ow2ds_glyphs", 1, true) then
      if mode == "r" then return env.files[path] and { close = function() end } or nil end
      local f = { buf = {} }
      env.files[path] = f
      env.events = env.events or {}
      function f:write(t) f.buf[#f.buf + 1] = t; return f end
      function f:flush() end
      function f:close() env.events[#env.events + 1] = "CLOSE " .. path end
      return f
    end
    return real_open(path, mode)
  end
  local ok, err = pcall(dofile, MAIN)
  env.raised = (not ok) and err or nil
  return env
end

local function ticks(env, n) for _ = 1, n do env.loop() end end

-- 1. Nothing found: no raise, no pipe traffic, no warnings.
local env = run({ FindFirstOf = function() return nil end, FindAllOf = function() return nil end })
H.eq(env.raised, nil, "loads with nothing found")
H.truthy(env.loop, "registers the poll loop")
H.truthy(pcall(ticks, env, 5), "ticks without raising")
H.eq(env.opens, 0, "pipe never opened when there is nothing to say")
H.eq(#env.written, 0, "no lines written when nothing is found")
for _, s in ipairs(env.printed) do
  H.eq(s:find("warn") or s:find("error"), nil, "quiet: " .. s)
end

-- 2. Bare stubs (every function absent).
env = run({})
H.eq(env.raised, nil, "loads with bare stubs")
H.truthy(pcall(ticks, env, 3), "ticks with bare stubs")

-- 3. Every UE4SS function raises.
local function boom() error("boom") end
env = run({ FindFirstOf = boom, FindAllOf = boom, StaticFindObject = boom, RegisterHook = boom, NotifyOnNewObject = boom,
  ExecuteInGameThread = boom, RegisterKeyBind = boom })
H.eq(env.raised, nil, "loads when every call raises")
H.truthy(pcall(ticks, env, 3), "ticks when every call raises")

-- 4. No LoopAsync at all.
env = run({ LoopAsync = false })
H.eq(env.raised, nil, "loads without LoopAsync")

-- 5. A fake world. Proves the wiring only: the property names it answers to are this mod's guesses.
-- Objects reflect their own keys, as a real class would, so absent properties are known to be absent.
local function obj(t)
  t.IsValid = function() return true end
  t.GetFullName = function() return "Fake" end
  local keys = {}
  for k, v in pairs(t) do if type(v) ~= "function" then keys[#keys + 1] = k end end
  t.GetClass = function()
    return {
      GetFullName = function() return "Class /Fake." .. tostring(keys[1]) end,
      GetFName = function() return { ToString = function() return "FakeClass" end } end,
      ForEachProperty = function(self, cb) for _, k in ipairs(keys) do cb({ GetFName = function() return { ToString = function() return k end } end }) end end,
      GetSuperStruct = function() return nil end,
    }
  end
  return t
end
local weapon = obj{ AdaptiveTriggerMode = "Melee", bIsReloading = false }
local pc = obj{ Pawn = obj{ CurrentWeapon = weapon } }
local function world(class)
  if class == "PlayerController" then return pc end
  return nil
end
local hooks = {}
env = run({ FindFirstOf = world, FindAllOf = function() return nil end, RegisterHook = function(path) hooks[#hooks + 1] = path end })
H.eq(env.raised, nil, "loads with a fake world")
H.eq(#hooks, 0, "no hooks: neither subsystem has an instance on PC")
ticks(env, 2)
local joined = table.concat(env.written)
H.truthy(joined:find("trigger right feedback 5 3\n", 1, true), "a readable fire mode reaches the pipe through the fallback")
H.truthy(joined:find("hello 1\n", 1, true), "hello on connect")
H.eq(env.opens, 1, "one open")
for line in joined:gmatch("[^\n]+") do H.truthy(H.valid_line(line), "valid: " .. line) end
local before = #env.written
ticks(env, 2)
H.eq(table.concat(env.written, "", before + 1):find("trigger", 1, true), nil, "no duplicate trigger lines")
weapon.bIsReloading = true
ticks(env, 1)
H.truthy(table.concat(env.written, "", before + 1):find("trigger right off\n", 1, true), "reload releases triggers")

-- 5b. A weapon with nothing readable sends nothing and says it is waiting, once.
local bare = obj{ Name = "x" }
pc = obj{ Pawn = obj{ CurrentWeapon = bare } }
env = run({ FindFirstOf = world, FindAllOf = function() return nil end })
ticks(env, 5)
H.eq(#env.written, 0, "nothing sent when the weapon exposes no data")
local waiting = 0
for _, p in ipairs(env.printed) do if p:find("waiting on data", 1, true) then waiting = waiting + 1 end end
H.eq(waiting, 1, "waiting-on-data is logged exactly once")

-- 5c. LoadAsset and ForEachUObject are passed through to the code that uses them.
do
  local settings = obj{ AdaptiveTriggerData = "/Game/Data/Profiles.Profiles" }
  local loads = {}
  env = run({
    FindFirstOf = function() end, FindAllOf = function() return {} end,
    StaticFindObject = function(p) if p:find("Default__AdaptiveTriggerSettings", 1, true) then return settings end end,
    LoadAsset = function(p) loads[#loads + 1] = p end,
  })
  ticks(env, 1)
  H.eq(loads[1], "/Game/Data/Profiles.Profiles", "LoadAsset reaches the loader")
end

-- 6. Pipe absent: no raise, and a burst of ticks does not hammer the pipe.
pc = obj{ Pawn = obj{ CurrentWeapon = weapon } }
env = run({ FindFirstOf = world, FindAllOf = function() return nil end }, { no_pipe = true })
H.truthy(pcall(ticks, env, 50), "ticks with the pipe absent")
H.truthy(env.opens <= 2, "burst of ticks does not hammer the pipe (opens=" .. env.opens .. ")")

-- 7. Probe on: F8 is bound, the automatic run fires 20 s after the controller leaves the main menu,
-- and each run writes a new numbered file.
local real_loadfile, real_clock = loadfile, os.clock
local now = 100
os.clock = function() return now end
_G.loadfile = function(p)
  if tostring(p):find("config.lua", 1, true) then return function() return { probe = true, glyphs = false, probe_path = "R/ow2ds_probe.txt" } end end
  return real_loadfile(p)
end
local class_name = "OwMainMenuPlayerController_BP_C"
local function named(n) return { IsValid = function() return true end, GetFullName = function() return "Controller /Fake" end, GetClass = function() return { GetFName = function() return { ToString = function() return n end } end, GetFullName = function() return "Class " .. n end, ForEachProperty = function() end, ForEachFunction = function() end } end } end
local binds = {}
local scanned = false
env = run({
  FindFirstOf = function(c) if c == "PlayerController" then return named(class_name) end end,
  FindAllOf = function() return {} end,
  Key = { F8 = 119 },
  ForEachUObject = function() scanned = true end,
  RegisterKeyBind = function(key, cb) binds[key] = cb end,
})
H.eq(env.raised, nil, "loads with the probe on")
H.truthy(binds[119], "F8 is bound")
ticks(env, 1)
now = 200; ticks(env, 1)
H.eq(next(env.files), nil, "nothing written while in the main menu")
class_name = "OwPlayerController_BP_C"
now = 300; ticks(env, 1)
now = 319; ticks(env, 1)
H.eq(next(env.files), nil, "19 seconds after leaving the menu: not yet")
now = 321; ticks(env, 1)
H.truthy(env.files["R/ow2ds_probe.txt"], "automatic run wrote the first report")
now = 400; ticks(env, 3)
local n = 0; for _ in pairs(env.files) do n = n + 1 end
H.eq(n, 1, "automatic run happens once")
binds[119]()
H.truthy(env.files["R/ow2ds_probe_2.txt"], "F8 wrote a second, numbered report")
binds[119]()
H.truthy(env.files["R/ow2ds_probe_3.txt"], "and a third")
H.eq(scanned, true, "ForEachUObject reaches the probe's scan")
os.clock, _G.loadfile = real_clock, real_loadfile

-- 8. Order of a run: probe report written and closed first, the swap a few seconds later,
-- F7 restores. Fake clock, fake world holding the icon data properties.
do
  package.loaded["fakes"] = nil
  local F = require("fakes")
  local events = {}
  local holder_cls = F.class("BlueprintGeneratedClass /Game/UI/Data.Data_C", { { "XboxControllerData", "ObjectProperty" }, { "SonyControllerData", "ObjectProperty" } })
  local icons_cls = F.class("BlueprintGeneratedClass /Game/UI/Icons.Icons_C", {})
  local xbox = F.object({}, { path = "Icons_C /Game/UI/Xbox.Xbox", cls = icons_cls })
  local sony = F.object({}, { path = "Icons_C /Game/UI/Sony.Sony", cls = icons_cls })
  local holder = F.object({ XboxControllerData = xbox, SonyControllerData = sony }, { path = "Data_C /Game/UI/Data.Data_C_1", cls = holder_cls, on_write = function(k) events[#events + 1] = "WRITE" end })
  local controller_name = "OwMainMenuPlayerController_BP_C"
  local pc = F.object({}, { path = "Controller /Fake", cls = F.class("Class /Game/" .. controller_name, {}) })
  local clock_now = 1000
  os.clock = function() return clock_now end
  _G.loadfile = function(p)
    if tostring(p):find("config.lua", 1, true) then return function() return { probe = true, glyphs = true, probe_path = "R/ow2ds_probe.txt" } end end
    return real_loadfile(p)
  end
  local binds = {}
  env = run({
    FindFirstOf = function(c) if c == "PlayerController" then return pc end end,
    FindAllOf = function(c) if c == "Data_C" then return { holder } end return {} end,
    StaticFindObject = function(p) if p == "/Game/UI/Xbox.Xbox" then return xbox end end,
    ForEachUObject = function(cb) cb(holder_cls, 0, 1); cb(holder, 0, 2) end,
    Key = { F7 = 118, F8 = 119 },
    RegisterKeyBind = function(key, cb) binds[key] = cb end,
  })
  H.eq(env.raised, nil, "loads with probe and glyphs on")
  H.truthy(binds[118] and binds[119], "F7 and F8 are bound")
  local function pump(n) for _ = 1, n do env.loop() end; for _, e in ipairs(env.events or {}) do events[#events + 1] = e end; env.events = {} end
  pump(1)
  clock_now = 1100; pump(1)
  H.eq(#events, 0, "nothing while in the main menu")
  H.eq(holder.XboxControllerData, xbox, "icons untouched in the menu")
  pc = F.object({}, { path = "Controller /Fake", cls = F.class("Class /Game/OwPlayerController_BP_C", {}) })
  clock_now = 1200; pump(1)
  clock_now = 1220; pump(1)
  local function pos(name) for i, e in ipairs(events) do if e:find(name, 1, true) then return i end end end
  H.truthy(pos("CLOSE R/ow2ds_probe.txt"), "probe report written and closed at 20 s")
  H.eq(pos("WRITE"), nil, "no write in the same tick as the probe")
  clock_now = 1223; pump(1)
  H.eq(pos("WRITE"), nil, "no write 3 s after the probe")
  clock_now = 1226; pump(1)
  H.truthy(pos("WRITE"), "the swap runs a few seconds after the probe report")
  H.truthy(pos("CLOSE R/ow2ds_probe.txt") < pos("WRITE"), "probe file closed before the write")
  H.eq(holder.XboxControllerData, sony, "swapped")
  H.truthy(env.files["R/ow2ds_glyphs_1.txt"], "glyph report written beside the probe report")
  binds[118](); pump(0)
  H.eq(holder.XboxControllerData, xbox, "F7 restores")
  binds[118]()
  H.eq(holder.XboxControllerData, sony, "F7 again swaps")
  os.clock, _G.loadfile = real_clock, real_loadfile
end

io.open, _G.print = real_open, real_print
H.done("main")
