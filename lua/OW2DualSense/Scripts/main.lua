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
  for _, n in ipairs{ "FindFirstOf", "FindAllOf", "StaticFindObject", "LoadAsset", "ForEachUObject",
    "LoopAsync", "ExecuteInGameThread", "RegisterKeyBind" } do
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

  local probe_hook  -- set below when the probe is enabled; observed from tick
  local KEEPALIVE_SECONDS = 2
  local last_keepalive = os.clock()
  local busy = false

  local function tick()
    if busy then return end
    busy = true
    local ok, err = pcall(function()
      -- Data assets are not loaded on PC; this loads them (game thread) and retries every 30 s until it works.
      if cfg.triggers or cfg.lightbar then game.ensure_assets() end
      if probe_hook then probe_hook() end
      local snap = game.snapshot{ triggers = cfg.triggers, lightbar = cfg.lightbar, colour = cfg.lightbar_colour }
      for _, ev in ipairs(poller:events(snap)) do
        for _, line in ipairs(state:handle(ev)) do pipe:send(line) end
      end
      -- A write is the only way to notice the DLL restarted; the keepalive is a harmless `hello`.
      local now = os.clock()
      if now - last_keepalive >= KEEPALIVE_SECONDS then
        last_keepalive = now
        pipe:send("hello 1")
      end
    end)
    busy = false
    if not ok then L.once("error", "tick failed: " .. tostring(err)) end
  end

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

  local function bind_key(name, label, fn)
    if type(ue.RegisterKeyBind) == "function" and type(ue.Key) == "table" and ue.Key[name] then
      -- The callback's thread is undocumented, so hop to the game thread.
      local ok, err = pcall(ue.RegisterKeyBind, ue.Key[name], function()
        local go = function() local rok, rerr = pcall(fn); if not rok then L.once("error", tostring(rerr)) end end
        if type(ue.ExecuteInGameThread) == "function" then pcall(ue.ExecuteInGameThread, go) else go() end
      end)
      if not ok then L.warn("RegisterKeyBind " .. name .. " failed: " .. tostring(err)) else L.info(label) end
    else
      L.debug("Key." .. name .. " is not available; the " .. name .. " binding is skipped")
    end
  end

  if cfg.probe or cfg.glyphs then
    local probe_base = cfg.probe_path or (DIR .. "../ow2ds_probe.txt")
    local report_dir = probe_base:match("^(.*[/\\])") or (DIR .. "../")
    local glyphs = require("ow2ds.glyphs").new{ game = game, log = L, ue = ue, clock = os.clock }
    local probe = cfg.probe and require("ow2ds.probe").new{ game = game, log = L, ue = ue, clock = os.clock, glyphs = glyphs } or nil

    -- Automatic run, 20 seconds after the player controller stops being the main-menu one:
    -- the probe report is written and closed first, and only a few seconds later does the swap run,
    -- so a crash in the write cannot cost the report.
    local SWAP_DELAY_SECONDS = 5
    local watch = require("ow2ds.probe_logic").new_menu_watch{ delay = 20, menu_word = "MainMenu" }
    local swap_due
    probe_hook = function()
      local now = os.clock()
      if watch:observe(now, game.controller_class()) then
        local reported = true
        if probe then reported = probe.run(probe_base, "automatic, 20 s after leaving the main menu") ~= nil end
        -- The delay runs from when the report is closed (the probe can take a while), and a failed report holds the swap back.
        if cfg.glyphs and reported then swap_due = os.clock() + SWAP_DELAY_SECONDS end
        if cfg.glyphs and not reported then L.warn("glyphs: the probe report was not written, so the swap is not attempted") end
      end
      if swap_due and now >= swap_due then
        swap_due = nil
        glyphs.apply(report_dir, "automatic, " .. SWAP_DELAY_SECONDS .. " s after the probe report")
      end
      if cfg.glyphs then glyphs.recheck(report_dir) end
    end

    if probe then bind_key("F8", "probe: press F8 to write a report", function() probe.run(probe_base, "F8") end) end
    if cfg.glyphs then bind_key("F7", "glyphs: press F7 to restore the Xbox icons (again to swap)", function() glyphs.toggle(report_dir) end) end
  end

  L.info("started (triggers=" .. tostring(cfg.triggers) .. ", lightbar=" .. tostring(cfg.lightbar) .. ", probe=" .. tostring(cfg.probe) .. ")")
end

local ok, err = pcall(start)
if not ok then pcall(print, "[OW2DualSense] error: start-up failed: " .. tostring(err) .. "\n") end
