-- UE4SS entry point. Wiring only; decisions live in ow2ds/*.lua. Nothing here may raise into
-- UE4SS, so the whole start-up and every callback run under pcall. (pcall cannot catch an access
-- violation, which is what the breadcrumb file is for: see ow2ds/breadcrumb.lua.)
local function script_dir()
  local src = debug.getinfo(1, "S").source or ""
  return src:match("^@(.*[/\\])") or "./"
end

local DIR = script_dir()
package.path = DIR .. "?.lua;" .. package.path

local function start()
  local settings_mod = require("ow2ds.settings")
  local log_mod = require("ow2ds.log")
  local logic = require("ow2ds.probe_logic")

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
  for _, n in ipairs{ "FindFirstOf", "FindAllOf", "StaticFindObject", "LoadAsset", "LoopAsync", "ExecuteInGameThread", "RegisterKeyBind" } do
    ue[n] = _G[n]
  end
  ue.Key = _G.Key

  local probe_base = cfg.probe_path or (DIR .. "../ow2ds_probe.txt")
  local report_dir = probe_base:match("^(.*[/\\])") or (DIR .. "../")

  -- Crash attribution first: if the last run died inside a step, say so and switch that step off.
  local bc = require("ow2ds.breadcrumb").new{ dir = report_dir, log = L }
  bc:start()

  local state = require("ow2ds.state").new{ default_lightbar = cfg.default_lightbar }
  local poller = require("ow2ds.poller").new()
  local game = require("ow2ds.game").new{ ue = ue, log = L, bc = bc, clock = os.clock }
  local tabledump = require("ow2ds.tabledump")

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

  -- Stages: each behind its own flag, activated a few seconds after the one before.
  local start_time = os.clock()
  local stager = require("ow2ds.stager").new({
    { id = "data", enabled = cfg.data, after = 5 },
    { id = "triggers", enabled = cfg.triggers, after = 10 },
    { id = "release", enabled = cfg.release, after = 15 },
    { id = "lightbar", enabled = cfg.lightbar, after = 20 },
    { id = "glyphs", enabled = cfg.glyphs, after = 25 },
  }, start_time)

  local function run_stage(id, fn)
    local ok, err = pcall(fn)
    bc:idle()
    if not ok then
      L.error("stage " .. id .. " failed and is switched off: " .. tostring(err))
      stager:fail(id)
    end
  end

  local function write_data_report()
    local lines = {}
    for _, label in ipairs{ "triggers", "lightbar" } do
      local d = game.data()[label]
      if d then for _, l in ipairs(tabledump.lines(d, { label = label })) do lines[#lines + 1] = l end end
    end
    local function exists(p) local f = io.open(p, "r"); if f then f:close(); return true end return false end
    local path = logic.numbered_path(report_dir .. "ow2ds_data", ".txt", exists)
    local f = io.open(path, "w")
    if not f then L.warn("data: cannot write " .. path); return end
    f:write(table.concat(lines, "\n") .. "\n")
    f:close()
    L.info("data: report written to " .. path)
  end

  local glyphs
  if cfg.glyphs or cfg.probe then
    glyphs = require("ow2ds.glyphs").new{ game = game, log = L, clock = os.clock }
  end
  local probe = cfg.probe and require("ow2ds.probe").new{ game = game, log = L, ue = ue, clock = os.clock, bc = bc, glyphs = glyphs } or nil

  -- Automatic probe and swap: 20 seconds after the player controller appears, the probe report is
  -- written and closed first, and only five seconds after that does the swap run, so a crash in the
  -- write cannot cost the report.
  local SWAP_DELAY_SECONDS = 5
  local watch = (cfg.probe or cfg.glyphs) and logic.new_menu_watch{ delay = 20, menu_word = "MainMenu" } or nil
  local swap_due

  local ROTATION = { "release", "weapon", "release", "lightbar" }
  local tick_n = 0
  local last_keepalive = os.clock()
  local KEEPALIVE_SECONDS = 2
  local busy = false

  local function merge(into, from) if type(from) == "table" then for k, v in pairs(from) do into[k] = v end end end

  local function tick()
    if busy then return end
    busy = true
    local ok, err = pcall(function()
      local now = os.clock()
      for _, id in ipairs(stager:newly_active(now)) do L.info("stage active: " .. id) end

      if stager:active("data", now) then
        run_stage("data", function()
          local _, fresh = game.load_data()
          if #fresh > 0 then write_data_report() end
        end)
      end

      -- One group per tick, so the breadcrumb writes stay at a few per second.
      local group = ROTATION[(tick_n % #ROTATION) + 1]
      tick_n = tick_n + 1
      local snap = { weapon_known = false }
      if group == "release" and stager:active("release", now) then run_stage("release", function() merge(snap, game.group_release()) end)
      elseif group == "weapon" and stager:active("triggers", now) then run_stage("triggers", function() merge(snap, game.group_weapon()) end)
      elseif group == "lightbar" and stager:active("lightbar", now) then run_stage("lightbar", function() merge(snap, game.group_lightbar()) end) end
      if stager:active("lightbar", now) then
        local lb = game.data().lightbar
        if lb and lb.default then snap.default = lb.default end
      end
      bc:idle()

      for _, ev in ipairs(poller:events(snap)) do
        for _, line in ipairs(state:handle(ev)) do pipe:send(line) end
      end

      if watch and not watch.fired then
        if watch:observe(now, game.controller_class()) then
          bc:idle()
          local reported = true
          if probe then reported = probe.run(probe_base, "automatic, 20 s after the player controller appeared") ~= nil end
          if cfg.glyphs and reported then swap_due = os.clock() + SWAP_DELAY_SECONDS end
          if cfg.glyphs and not reported then L.warn("glyphs: the probe report was not written, so the swap is not attempted") end
        end
      end
      if swap_due and now >= swap_due and stager:active("glyphs", now) then
        swap_due = nil
        run_stage("glyphs", function() glyphs.apply(report_dir, "automatic, " .. SWAP_DELAY_SECONDS .. " s after the probe report") end)
      end
      if glyphs and cfg.glyphs and stager:active("glyphs", now) then run_stage("glyphs", function() glyphs.recheck(report_dir) end) end
      bc:idle()

      -- A write is the only way to notice the DLL restarted; the keepalive is a harmless `hello`.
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
        local go = function() local rok, rerr = pcall(fn); bc:idle(); if not rok then L.once("error", tostring(rerr)) end end
        if type(ue.ExecuteInGameThread) == "function" then pcall(ue.ExecuteInGameThread, go) else go() end
      end)
      if not ok then L.warn("RegisterKeyBind " .. name .. " failed: " .. tostring(err)) else L.info(label) end
    else
      L.debug("Key." .. name .. " is not available; the " .. name .. " binding is skipped")
    end
  end
  if probe then bind_key("F8", "probe: press F8 to write a report", function() probe.run(probe_base, "F8") end) end
  if cfg.glyphs and glyphs then bind_key("F7", "glyphs: press F7 to restore the Xbox icons (again to swap)", function() glyphs.toggle(report_dir) end) end

  L.info(("started (data=%s triggers=%s release=%s lightbar=%s glyphs=%s probe=%s); stages activate 5 s apart"):format(
    tostring(cfg.data), tostring(cfg.triggers), tostring(cfg.release), tostring(cfg.lightbar), tostring(cfg.glyphs), tostring(cfg.probe)))
end

local ok, err = pcall(start)
if not ok then pcall(print, "[OW2DualSense] error: start-up failed: " .. tostring(err) .. "\n") end
