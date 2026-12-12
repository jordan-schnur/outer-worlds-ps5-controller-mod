package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")

local MAIN = (arg[0]:match("^(.*)[/\\]") or ".") .. "/../OW2DualSense/Scripts/main.lua"
local real_open, real_print = io.open, print
local GLOBALS = { "FindFirstOf", "FindAllOf", "StaticFindObject", "RegisterHook", "NotifyOnNewObject", "LoopAsync",
  "ExecuteInGameThread", "ExecuteWithDelay", "RegisterKeyBind", "RegisterConsoleCommandHandler", "Key" }

-- Runs main.lua with the given UE4SS stubs. Returns what was printed, written to the
-- pipe, how often the pipe was opened, and the registered loop callback.
local function run(stubs, opts)
  opts = opts or {}
  local env = { printed = {}, written = {}, opens = 0, delayed = {} }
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
local function obj(t)
  t.IsValid = function() return true end
  t.GetFullName = function() return "Fake" end
  return t
end
local profile = { bEnableTriggers = true, AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 }
local weapon = obj{ WeaponTriggerProfiles = { MainFireProfile = profile }, bIsReloading = false }
local pc = obj{ Pawn = obj{ CurrentWeapon = weapon } }
local sub = obj{ bIsGamePaused = false }
local function world(class)
  if class == "PlayerController" then return pc end
  if class == "ArkansasAdaptiveTriggerSubsystem" then return sub end
  return nil
end
local hooks = {}
env = run({ FindFirstOf = world, FindAllOf = function() return nil end, RegisterHook = function(path) hooks[#hooks + 1] = path end })
H.eq(env.raised, nil, "loads with a fake world")
H.truthy(#hooks > 0, "hooks attempted")
ticks(env, 2)
local joined = table.concat(env.written)
H.truthy(joined:find("trigger right weapon 4 6 6\n", 1, true), "weapon profile reaches the pipe")
H.truthy(joined:find("hello 1\n", 1, true), "hello on connect")
H.eq(env.opens, 1, "one open")
for line in joined:gmatch("[^\n]+") do H.truthy(H.valid_line(line), "valid: " .. line) end
local before = #env.written
ticks(env, 2)
H.eq(table.concat(env.written, "", before + 1):find("trigger", 1, true), nil, "no duplicate trigger lines")
sub.bIsGamePaused = true
ticks(env, 1)
H.truthy(table.concat(env.written, "", before + 1):find("trigger right off\n", 1, true), "pause releases triggers")

-- 6. Pipe absent: no raise, and a burst of ticks does not hammer the pipe.
env = run({ FindFirstOf = world, FindAllOf = function() return nil end }, { no_pipe = true })
H.truthy(pcall(ticks, env, 50), "ticks with the pipe absent")
H.truthy(env.opens <= 2, "burst of ticks does not hammer the pipe (opens=" .. env.opens .. ")")

io.open, _G.print = real_open, real_print
H.done("main")
