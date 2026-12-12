-- UE4SS entry point. Wiring only; decisions live in ow2ds/*.lua. Nothing here may raise
-- into UE4SS, so the whole start-up and every callback run under pcall.
local function script_dir()
  local src = debug.getinfo(1, "S").source or ""
  return src:match("^@(.*[/\\])") or "./"
end

local DIR = script_dir()
package.path = DIR .. "?.lua;" .. package.path

local function start()
  local settings_mod = require("ow2ds.settings")
  local log_mod = require("ow2ds.log")

  local user
  local chunk = loadfile(DIR .. "config.lua")
  if chunk then
    local ok, res = pcall(chunk)
    if ok then user = res end
  end
  local cfg = settings_mod.resolve(user)
  local L = log_mod.new{ print = print, level = cfg.log_level }
  if not chunk then L.warn("config.lua not found next to main.lua; using defaults") end

  local ue = {}
  for _, n in ipairs{ "FindFirstOf", "FindAllOf", "StaticFindObject", "RegisterHook", "NotifyOnNewObject",
    "LoopAsync", "ExecuteInGameThread", "ExecuteWithDelay", "RegisterKeyBind" } do
    ue[n] = _G[n]
  end
  ue.Key = _G.Key

  local state = require("ow2ds.state").new{ default_lightbar = cfg.default_lightbar, low_health = cfg.low_health }
  local poller = require("ow2ds.poller").new()
  local game = require("ow2ds.game").new{ ue = ue, log = L }

  local pipe
  pipe = require("ow2ds.pipe").new{
    open = function(...) return io.open(...) end,
    clock = os.clock,
    log = function(m) L.once("warn", m) end,
    -- A fresh connection starts from the DLL's reset state, so resend everything current.
    on_connect = function(p)
      p:send("hello 1")
      for _, line in ipairs(state:replay()) do p:send(line) end
    end,
  }

  local glyphs  -- created below when enabled; polled from tick
  local KEEPALIVE_SECONDS = 2
  local last_keepalive = os.clock()
  local busy = false

  local function tick()
    if busy then return end
    busy = true
    local ok, err = pcall(function()
      local snap = game.snapshot{ triggers = cfg.triggers, lightbar = cfg.lightbar, colour = cfg.lightbar_colour }
      for _, ev in ipairs(poller:events(snap)) do
        for _, line in ipairs(state:handle(ev)) do pipe:send(line) end
      end
      -- A write is the only way to notice the DLL restarted; the keepalive is a harmless `hello`.
      if glyphs then glyphs.maintain() end
      local now = os.clock()
      if now - last_keepalive >= KEEPALIVE_SECONDS then
        last_keepalive = now
        pipe:send("hello 1")
      end
    end)
    busy = false
    if not ok then L.once("error", "tick failed: " .. tostring(err)) end
  end

  if cfg.triggers then game.register_hooks(tick) end

  if type(ue.LoopAsync) == "function" then
    -- LoopAsync's thread is not documented; touch game objects only on the game thread.
    local ok, err = pcall(ue.LoopAsync, cfg.poll_ms, function()
      if type(ue.ExecuteInGameThread) == "function" then
        pcall(ue.ExecuteInGameThread, tick)
      else
        tick()
      end
      return false
    end)
    if not ok then L.error("LoopAsync failed: " .. tostring(err)) end
  else
    L.error("LoopAsync is not available; the mod will do nothing")
  end

  local function later(ms, fn)
    if type(ue.ExecuteWithDelay) ~= "function" then return end
    local ok, err = pcall(ue.ExecuteWithDelay, ms, function()
      local run = function() local rok, rerr = pcall(fn); if not rok then L.once("error", tostring(rerr)) end end
      if type(ue.ExecuteInGameThread) == "function" then pcall(ue.ExecuteInGameThread, run) else run() end
    end)
    if not ok then L.warn("ExecuteWithDelay failed: " .. tostring(err)) end
  end

  if cfg.glyphs then
    glyphs = require("ow2ds.glyphs").new{ game = game, log = L, clock = os.clock }
    -- The UI may not exist at start-up; `maintain` (run every poll) re-applies later when it is lost.
    later(10000, glyphs.apply)
  end

  if cfg.probe then
    local probe = require("ow2ds.probe").new{ game = game, log = L, ue = ue }
    local path = cfg.probe_path or (DIR .. "../ow2ds_probe.txt")
    local function run() probe.run(path) end
    later(30000, run)
    if type(ue.RegisterKeyBind) == "function" and type(ue.Key) == "table" and ue.Key.F10 then
      pcall(ue.RegisterKeyBind, ue.Key.F10, function() pcall(run) end)
    end
  end

  L.info("started (triggers=" .. tostring(cfg.triggers) .. ", lightbar=" .. tostring(cfg.lightbar) .. ", glyphs=" .. tostring(cfg.glyphs) .. ", probe=" .. tostring(cfg.probe) .. ")")
end

local ok, err = pcall(start)
if not ok then pcall(print, "[OW2DualSense] error: start-up failed: " .. tostring(err) .. "\n") end
