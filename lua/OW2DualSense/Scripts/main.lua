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
  for _, n in ipairs{ "FindFirstOf", "FindAllOf", "StaticFindObject", "LoadAsset", "LoopAsync", "ExecuteInGameThread", "RegisterKeyBind", "RegisterConsoleCommandHandler" } do
    ue[n] = _G[n]
  end
  ue.Key = _G.Key

  local probe_base = cfg.probe_path or (DIR .. "../ow2ds_probe.txt")
  local report_dir = probe_base:match("^(.*[/\\])") or (DIR .. "../")

  -- Crash attribution first: if the last run died inside a step, say so and switch that step off.
  local bc = require("ow2ds.breadcrumb").new{ dir = report_dir, log = L }
  bc:start()

  -- The signal trace: every read result when it changes, and what observed features would have sent.
  local signal
  if cfg.trace then
    local trace_mod = require("ow2ds.trace")
    local function exists(p) local f = io.open(p, "r"); if f then f:close(); return true end return false end
    local path = logic.numbered_path(report_dir .. "ow2ds_trace", ".txt", exists)
    signal = trace_mod.new{ open = function(...) return io.open(...) end, path = path, now = os.clock,
      wall = trace_mod.wall_clock(os.time, os.clock, os.date) }
    if signal.on then L.info("trace: writing " .. path) else L.warn("trace: cannot write " .. path .. "; no trace this run"); signal = nil end
  end

  local state_opts = { default_lightbar = cfg.default_lightbar, block_feel = cfg.block_feel }
  local state = require("ow2ds.state").new(state_opts)
  -- Features set to "observe" make their reads and send nothing; the observer says what they would have sent.
  local observer = require("ow2ds.observe").new{ modes = cfg, state_opts = state_opts }
  local mirror = require("ow2ds.game_settings").new()
  local menu = require("ow2ds.menu_rows").new()
  local menu_mode = settings_mod.mode(cfg.game_menu)
  local poller_mod = require("ow2ds.poller")
  local poller = poller_mod.new()
  local game = require("ow2ds.game").new{ ue = ue, log = L, bc = bc, clock = os.clock, trigger_feel = cfg.trigger_feel, rechamber = cfg.rechamber, beam_continuous = cfg.beam_continuous,
    lightbar_poison = cfg.lightbar_poison, lightbar_medkit = cfg.lightbar_medkit, signal = signal }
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
      for _, line in ipairs(mirror:replay()) do p:send(line) end
      if menu_mode == "on" then for _, line in ipairs(menu:replay()) do p:send(line) end end
    end,
  }

  -- Stages: each behind its own flag, activated a few seconds after the one before.
  local start_time = os.clock()
  local stager = require("ow2ds.stager").new({
    { id = "data", enabled = cfg.data, after = 5 },
    { id = "triggers", enabled = cfg.triggers, after = 10 },
    { id = "release", enabled = cfg.release, after = 15 },
    { id = "lightbar", enabled = cfg.lightbar, after = 20 },
    { id = "game_settings", enabled = cfg.game_settings, after = 25 },
    { id = "pause", enabled = cfg.pause, after = 30 },
    { id = "rechamber", enabled = cfg.rechamber, after = 35 },
    { id = "block", enabled = cfg.block_feel, after = 40 },
    { id = "game_menu", enabled = cfg.game_menu ~= false, after = 45 },
    -- No delay: the swap must beat the menus (see glyph_auto.lua).
    { id = "glyphs", enabled = cfg.glyphs, after = 0 },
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
    glyphs = require("ow2ds.glyphs").new{ game = game, log = L, clock = os.clock, start = start_time }
  end
  local probe = cfg.probe and require("ow2ds.probe").new{ game = game, log = L, ue = ue, clock = os.clock, bc = bc, glyphs = glyphs } or nil

  -- Automatic probe: 20 seconds after the player controller appears. The icon swap no longer waits
  -- for it; it runs from the first poll, as soon as the game's icon objects exist (glyph_auto.lua).
  local watch = (cfg.probe or cfg.glyphs) and logic.new_menu_watch{ delay = 20, menu_word = "MainMenu" } or nil

  -- Nothing below the player controller is read until the controller has been the same object for
  -- settle_seconds (see settle.lua); the triggers are released meanwhile.
  local settle = require("ow2ds.settle").new(cfg.settle_seconds)
  local world_ready = false
  local datafile = require("ow2ds.datafile")
  local data_path = DIR .. "ow2ds_data.lua"
  local file_tried, file_ok = false, false
  local feel_path = DIR .. "ow2ds_feel.lua"
  local feel_tried = false

  -- Data source, in order: ow2ds_data.lua beside config.lua; then, only if load_assets_in_game is on, the running game.
  local function stage_data()
    if not file_tried then
      file_tried = true
      local tbl, err = datafile.read(data_path)
      if tbl then
        local errs = datafile.validate(tbl)
        if #errs == 0 then
          local d = datafile.to_data(tbl)
          local set = game.inject_data(d)
          file_ok = true
          L.info(("data: loaded from %s: %s%s"):format(data_path,
            d.triggers and ("%d common and %d custom trigger entries"):format(d.triggers.counts.common, d.triggers.counts.custom) or "no trigger section",
            d.lightbar and (", %d light bar states"):format((function() local n = 0 for _ in pairs(d.lightbar.states) do n = n + 1 end return n end)()) or ", no light bar section"))
          if #set > 0 then write_data_report() end
        else
          L.warn(("data: %s is invalid and was not used (%d problems); first ones:"):format(data_path, #errs))
          for i = 1, math.min(#errs, 10) do L.warn("data:   " .. errs[i]) end
        end
      elseif err == "not found" then
        L.info("data: no ow2ds_data.lua beside config.lua")
      else
        L.warn("data: ow2ds_data.lua could not be read: " .. tostring(err))
      end
      if not file_ok and not cfg.load_assets_in_game then
        L.warn("data: no data source: ow2ds_data.lua is missing or invalid and load_assets_in_game is off, so no trigger lines or light bar states will be sent")
      end
    end
    if cfg.trigger_feel and not feel_tried then
      feel_tried = true
      -- Optional: without it the trigger feel uses the fire mode's live timing alone.
      local tbl, err = datafile.read(feel_path, nil, "ow2ds_feel.lua")
      local errs = tbl and require("ow2ds.feel").validate(tbl) or nil
      if tbl and #errs == 0 then
        local n = 0
        for _ in pairs(tbl.weapons) do n = n + 1 end
        game.inject_feel(tbl.weapons)
        L.info(("feel: loaded %d weapons from %s"):format(n, feel_path))
      elseif tbl then
        L.warn(("feel: %s is invalid and was not used (%d problems); first ones:"):format(feel_path, #errs))
        for i = 1, math.min(#errs, 10) do L.warn("feel:   " .. errs[i]) end
      elseif err == "not found" then
        L.info("feel: no ow2ds_feel.lua beside config.lua; the trigger feel uses the fire mode's timing alone")
      else
        L.warn("feel: ow2ds_feel.lua could not be read: " .. tostring(err))
      end
    end
    if not file_ok and cfg.load_assets_in_game then
      local _, fresh = game.load_data()
      if #fresh > 0 then write_data_report() end
    end
  end

  -- The game's toggles change only in its menu, so a slow read is enough.
  local GAME_SETTINGS_SECONDS = 2
  local last_game_settings = nil
  local function stage_game_settings()
    local r = game.group_game_settings()
    if not r then L.once("info", "game settings: the game's settings object is not there yet"); return end
    local out = mirror:observe(r)
    if #out.baseline > 0 then
      local parts = {}
      for _, f in ipairs(out.baseline) do parts[#parts + 1] = f .. "=" .. tostring(r[f]) end
      L.info("game settings: first reading " .. table.concat(parts, " ") .. "; each row is followed once you change it in the game's menu")
    end
    for _, f in ipairs(out.started) do L.info("game settings: you changed " .. f .. " in the game's menu; following it from now on") end
    for _, line in ipairs(out.lines) do L.info("game settings: " .. line); pipe:send(line) end
  end

  -- Our menu rows change only in the menu too. The rows exist only with the menu pak, so every value
  -- read is the player's own; the first reading is sent, then every change (menu_rows.lua).
  local last_game_menu = nil
  local function stage_game_menu()
    local r = game.group_menu_rows()
    if not r then L.once("info", "menu rows: the game's settings subsystem is not there yet"); return end
    if next(r) == nil then L.once("info", "menu rows: none of our rows in the game's settings (menu pak not installed?); nothing to send") end
    for _, line in ipairs(menu:observe(r)) do
      if menu_mode == "on" then
        L.info("menu rows: " .. line)
        pipe:send(line)
      else
        L.info("observe: would send: " .. line)
        if signal then pcall(signal.note, signal, "WOULD", "observe", "would send: " .. line) end
      end
    end
  end

  -- Pause is read as often as release: a conversation or cutscene should free the triggers quickly.
  local ROTATION = { "release", "pause", "weapon", "release", "lightbar" }
  if cfg.block_feel then ROTATION[#ROTATION + 1] = "block" end
  local tick_n = 0
  local last_keepalive = os.clock()
  local KEEPALIVE_SECONDS = 2
  local busy = false
  local last_pc_id
  -- Marker presses waiting for the poll: the key handler only counts them.
  local marks_pending = 0

  local function merge(into, from) if type(from) == "table" then for k, v in pairs(from) do into[k] = v end end end

  local function tick()
    if busy then return end
    busy = true
    local ok, err = pcall(function()
      local now = os.clock()
      for _, id in ipairs(stager:newly_active(now)) do L.info("stage active: " .. id) end

      -- First, and before any wait for the world: the menus build their icons early.
      if glyphs and cfg.glyphs and stager:active("glyphs", now) then run_stage("glyphs", function() glyphs.auto_tick(report_dir) end) end

      if stager:active("data", now) then run_stage("data", stage_data) end

      -- The controller is found once per poll; everything else is reached from it, and only after the
      -- world has settled. While it has not, the triggers are held released (the game's level-transition reason).
      -- The controller is watched from the time the data stage would start (5 s), so that the world has
      -- settled by the time the first stage that reads below it activates.
      local needs_world = now - start_time >= 5 and (cfg.release or cfg.triggers or cfg.lightbar or cfg.game_settings or cfg.game_menu or cfg.pause or cfg.block_feel or cfg.dev_give or (watch and not watch.fired))
      local pc, pc_id
      if needs_world then pc, pc_id = game.controller() end
      world_ready = needs_world and settle:observe(now, pc_id) or false
      -- GlobalUIData is not owned by a level, so a level change only makes the re-check due at once;
      -- it does not wait for the settle period.
      if pc_id and pc_id ~= last_pc_id then
        game.level_changed()
        if glyphs then glyphs.level_changed() end
      end
      if pc_id ~= nil or needs_world then last_pc_id = pc_id end
      local snap = { weapon_known = false }
      if needs_world then snap.loading = not world_ready end

      -- One group per tick, so the breadcrumb writes stay at a few per second.
      local group = ROTATION[(tick_n % #ROTATION) + 1]
      tick_n = tick_n + 1
      if world_ready then
        if group == "release" and stager:active("release", now) then run_stage("release", function() merge(snap, game.group_release(pc)) end)
        elseif group == "weapon" and stager:active("triggers", now) then run_stage("triggers", function() merge(snap, game.group_weapon(pc)) end)
        elseif group == "pause" and stager:active("pause", now) then run_stage("pause", function() merge(snap, game.group_pause(pc, { cinematic = cfg.pause_cinematic })) end)
        elseif group == "block" and stager:active("block", now) then run_stage("block", function() merge(snap, game.group_block(pc)) end)
        elseif group == "lightbar" and stager:active("lightbar", now) then run_stage("lightbar", function() merge(snap, game.group_lightbar(pc)) end) end
      end
      -- A weapon that cycles its action after each shot is followed every tick, not once a rotation.
      if world_ready and game.watching_rechamber() and stager:active("rechamber", now) then
        run_stage("rechamber", function() merge(snap, game.group_rechamber(pc)) end)
      end
      if world_ready and stager:active("game_settings", now)
          and (last_game_settings == nil or now - last_game_settings >= GAME_SETTINGS_SECONDS) then
        last_game_settings = now
        run_stage("game_settings", stage_game_settings)
      end
      if world_ready and stager:active("game_menu", now)
          and (last_game_menu == nil or now - last_game_menu >= GAME_SETTINGS_SECONDS) then
        last_game_menu = now
        run_stage("game_menu", stage_game_menu)
      end
      if stager:active("lightbar", now) then
        local lb = game.data().lightbar
        if lb and lb.default then snap.default = lb.default end
      end
      bc:idle()

      if marks_pending > 0 then
        for _ = 1, marks_pending do
          local mok, n = pcall(function() return signal and signal:mark() end)
          if not mok then n = nil end
          if n then L.info("trace: MARK " .. n) end
        end
        marks_pending = 0
      end

      for _, ev in ipairs(poller:events(observer:split(snap))) do
        local hold, level = poller_mod.describe_hold(ev)
        if hold then L[level](hold) end
        for _, line in ipairs(state:handle(ev)) do pipe:send(line) end
      end
      -- Observe only reports; an error in it must not stop the poll.
      local ook, said = pcall(observer.step, observer, snap, state)
      if not ook then L.once("error", "observe: " .. tostring(said)); said = {} end
      for _, m in ipairs(said) do
        L.info("observe: " .. m)
        if signal then pcall(signal.note, signal, "WOULD", "observe", m) end
      end

      if watch and not watch.fired then
        if watch:observe(now, world_ready and "IndianaPlayerController" or nil) then
          bc:idle()
          if probe then probe.run(probe_base, "automatic, 20 s after the player controller appeared") end
        end
      end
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
  if probe then
    bind_key("F8", "probe: press F8 to write a report", function()
      if not world_ready then L.warn("probe: the world is settling or there is no player yet; press F8 again in a few seconds"); return end
      probe.run(probe_base, "F8")
    end)
  end
  if signal then
    bind_key(cfg.trace_mark_key, "trace: press " .. cfg.trace_mark_key .. " to write a MARK into the trace", function() marks_pending = marks_pending + 1 end)
  end
  if cfg.glyphs and glyphs then bind_key("F7", "glyphs: press F7 to restore the Xbox icons (again to swap)", function() glyphs.toggle(report_dir) end) end

  -- Developer command. Not built at all unless dev_give is on. It runs only when the player types it, hops to the
  -- game thread, and re-checks the settle guard there (docs/lua-mod.md, "Giving items").
  if cfg.dev_give then
    if type(ue.RegisterConsoleCommandHandler) == "function" and type(ue.ExecuteInGameThread) == "function" then
      local give = require("ow2ds.give").new{
        game = game, log = L,
        ready = function() return world_ready end,
        on_game_thread = function(fn)
          return pcall(ue.ExecuteInGameThread, function() local ok, err = pcall(fn); bc:idle(); if not ok then L.once("error", "give: " .. tostring(err)) end end)
        end,
      }
      local ok, err = pcall(ue.RegisterConsoleCommandHandler, "ow2ds_give", function(_, params, out)
        local hok, reply = pcall(function() return give:handle(params) end)
        if not hok then L.once("error", "give: " .. tostring(reply)); reply = "error; see the mod log" end
        if out ~= nil then pcall(function() out:Log(reply) end) end
        return true
      end)
      if ok then L.warn("dev_give is ON: the console command ow2ds_give adds items to your inventory and changes your save. Use a separate save.") else L.warn("RegisterConsoleCommandHandler ow2ds_give failed: " .. tostring(err)) end
    else
      L.warn("dev_give is on but RegisterConsoleCommandHandler or ExecuteInGameThread is not available; the command is not registered")
    end
  end

  L.info(("started (data=%s triggers=%s trigger_feel=%s release=%s lightbar=%s pause=%s rechamber=%s block_feel=%s glyphs=%s game_settings=%s game_menu=%s probe=%s lightbar_poison=%s lightbar_medkit=%s trace=%s); stages activate 5 s apart; the glyph swap starts at once"):format(
    tostring(cfg.data), tostring(cfg.triggers), tostring(cfg.trigger_feel), tostring(cfg.release), tostring(cfg.lightbar), tostring(cfg.pause), tostring(cfg.rechamber), tostring(cfg.block_feel), tostring(cfg.glyphs), tostring(cfg.game_settings), tostring(cfg.game_menu), tostring(cfg.probe),
    tostring(cfg.lightbar_poison), tostring(cfg.lightbar_medkit), tostring(cfg.trace)))
end

local ok, err = pcall(start)
if not ok then pcall(print, "[OW2DualSense] error: start-up failed: " .. tostring(err) .. "\n") end
