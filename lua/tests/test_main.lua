package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local F = require("fakes")

local MAIN = (arg[0]:match("^(.*)[/\\]") or ".") .. "/../OW2DualSense/Scripts/main.lua"
local real_open, real_print, real_clock, real_loadfile = io.open, print, os.clock, loadfile
local GLOBALS = { "FindFirstOf", "FindAllOf", "StaticFindObject", "LoadAsset", "ForEachUObject", "RegisterHook", "NotifyOnNewObject", "LoopAsync",
  "ExecuteInGameThread", "ExecuteWithDelay", "RegisterKeyBind", "RegisterConsoleCommandHandler", "Key" }

local clock_now = 1000
local env

-- Runs main.lua with the given UE4SS stubs and config. Files named ow2ds_* live in memory; the pipe is a recorder.
local function run(stubs, opts)
  opts = opts or {}
  env = { printed = {}, written = {}, opens = 0, files = opts.files or {}, events = {} }
  for _, n in ipairs(GLOBALS) do _G[n] = nil end
  _G.print = function(s) env.printed[#env.printed + 1] = s end
  for k, v in pairs(stubs) do _G[k] = v or nil end
  if not stubs.LoopAsync and stubs.LoopAsync ~= false then _G.LoopAsync = function(ms, cb) env.loop = cb end end
  if not stubs.ExecuteInGameThread then _G.ExecuteInGameThread = function(f) f() end end
  os.clock = function() return clock_now end
  _G.loadfile = function(p)
    if tostring(p):find("config.lua", 1, true) then
      if opts.config then return function() return opts.config end end
    end
    return real_loadfile(p)
  end
  io.open = function(path, mode)
    if path == "\\\\.\\pipe\\ow2ds" then
      env.opens = env.opens + 1
      if opts.no_pipe then return nil, "absent" end
      return { write = function(self, s) env.written[#env.written + 1] = s; return self end, flush = function() return true end, close = function() end, setvbuf = function() return true end }
    end
    if path:find("ow2ds_", 1, true) then
      if mode == "r" then
        if env.files[path] == nil then return nil end
        return { read = function() return env.files[path] end, close = function() end }
      end
      env.files[path] = ""
      local h = { pos = 0 }
      function h:seek(_, off) self.pos = off or 0 end
      function h:write(s) local cur = env.files[path]; env.files[path] = cur:sub(1, self.pos) .. s .. cur:sub(self.pos + #s + 1); self.pos = self.pos + #s; return self end
      function h:flush() end
      function h:close() env.events[#env.events + 1] = "CLOSE " .. path end
      return h
    end
    return real_open(path, mode)
  end
  local ok, err = pcall(dofile, MAIN)
  env.raised = (not ok) and err or nil
  return env
end

-- Lines other than the keepalive hello.
local function lines()
  local t = {}
  for _, l in ipairs(env.written) do if l ~= "hello 1\n" then t[#t + 1] = l end end
  return t
end
local function ticks(n, step)
  for _ = 1, n do clock_now = clock_now + (step or 0.25); env.loop() end
end
local function crumb() return (env.files[next(env.files) and (function() for p in pairs(env.files) do if p:find("breadcrumb", 1, true) then return p end end end)() or ""] or ""):match("^%s*(.-)%s*$") end

-- 1. nothing found: no raise, no pipe lines, no warnings, breadcrumb idle ------------------------------------------------------
run({ FindFirstOf = function() return nil end, FindAllOf = function() return nil end })
H.eq(env.raised, nil, "loads with nothing found"); H.truthy(env.loop, "registers the poll loop")
H.truthy(pcall(ticks, 200), "ticks without raising")
H.eq(#lines(), 0, "no lines written when nothing is found")
for _, s in ipairs(env.printed) do H.eq(s:find("warn:") or s:find("error:"), nil, "quiet: " .. s) end
H.eq(crumb(), "idle", "the breadcrumb ends idle")

-- 2. bare stubs, then every function raising ---------------------------------------------------------------------------------
run({}); H.eq(env.raised, nil, "loads with bare stubs"); H.truthy(pcall(ticks, 50), "ticks with bare stubs")
local function boom() error("boom") end
run({ FindFirstOf = boom, FindAllOf = boom, StaticFindObject = boom, LoadAsset = boom, ExecuteInGameThread = boom, RegisterKeyBind = boom })
H.eq(env.raised, nil, "loads when every call raises"); H.truthy(pcall(ticks, 50), "ticks when every call raises")
run({ LoopAsync = false }); H.eq(env.raised, nil, "loads without LoopAsync")

-- 3. previous run died: logged, step denied, denylist persisted --------------------------------------------------------------
do
  local report_dir = (arg[0]:match("^(.*)[/\\]") or ".") .. "/../OW2DualSense/Scripts/../"
  run({}, { files = { [report_dir .. "ow2ds_breadcrumb.txt"] = "weapon.firemode|FireMode" } })
  local found = false
  for _, m in ipairs(env.printed) do if m:find("previous run died during: weapon.firemode|FireMode", 1, true) then found = true end end
  H.truthy(found, "the previous crash is logged prominently")
  H.eq(env.files[report_dir .. "ow2ds_denylist.txt"], "weapon.firemode\n", "and the step is on the persisted denylist")
end

-- 4. a world with a player, a weapon and data ------------------------------------------------------------------------------------
local function world()
  local w = { reloading = false, paused = false }
  local wm = F.class("Class /Script/Arkansas.WeaponMode", {})
  local fm = F.class("Class /Script/Arkansas.FireMode", { { "FireMode", "EnumProperty" } }, F.class("Class /Script/Arkansas.RangedMode", {}, wm))
  local mode_cls = F.class("BlueprintGeneratedClass /Game/FireMode_Handgun.FireMode_Handgun_C", {}, fm)
  local weapon_cls = F.class("Class /Script/Arkansas.Weapon", { { "Name", "StructProperty" }, { "PrimaryMode", "ObjectProperty" } }, nil, { "IsReloading", "IsHolstered" })
  local equip_cls = F.class("Class /Script/Arkansas.EquipmentComponent", { { "EquippedWeapon", "ObjectProperty" } }, nil, { "IsUsingNRayScanner", "IsGadgetActivated" })
  local pawn_cls = F.class("Class /Game/Pawn.Pawn_C", { { "EquipmentComponent", "ObjectProperty" } })
  local pc_cls = F.class("Class /Game/PC.PC_C", { { "Pawn", "ObjectProperty" } })
  local ws_cls = F.class("Class /Script/Arkansas.IndianaWorldSettings", { { "PauserPlayerState", "ObjectProperty" } })
  local null = F.object({}, { path = "None", cls = pc_cls, invalid = true })
  w.weapon = F.object({ Name = { StringTableID = 1, StringID = 1, StringTableName = "x" }, PrimaryMode = F.object({ FireMode = 4 }, { path = "FireMode_Handgun_C /m", cls = mode_cls }),
    IsReloading = function() return w.reloading end, IsHolstered = function() return false end }, { path = "Weapon_PI_C /w", cls = weapon_cls })
  w.pc = F.object({ Pawn = F.object({ EquipmentComponent = F.object({ EquippedWeapon = w.weapon }, { path = "Eq /e", cls = equip_cls }) }, { path = "Pawn /p", cls = pawn_cls }) }, { path = "PC /pc", cls = pc_cls })
  w.pauser = F.object({}, { path = "PlayerState /ps", cls = F.class("Class /Script/Engine.PlayerState", {}) })
  w.ws = F.object({ PauserPlayerState = null }, { path = "IndianaWorldSettings /ws", cls = ws_cls })
  -- the trigger asset, loaded by LoadAsset from the soft path on the settings default object
  local map = function(entries) return { ForEach = function(self, cb) for _, e in ipairs(entries) do if cb(e[1], e[2]) then return end end end } end
  local profiles = { MainFireProfile = { ProfileType = 4, WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 }, AlternativeFireProfile = { ProfileType = 2, FeedbackPosition = 3, FeedbackStrength = 2 } }
  local asset_cls = F.class("Class /Script/ArkansasAdaptiveTriggers.AdaptiveTriggerDataAsset", { { "CommonWeaponTriggerProfiles", "MapProperty" }, { "CustomWeaponTriggerProfiles", "MapProperty" } })
  local asset = F.object({ CommonWeaponTriggerProfiles = map{ { { get = function() return 5 end }, { get = function() return profiles end } } }, CustomWeaponTriggerProfiles = map{} }, { path = "AdaptiveTriggerDataAsset /Game/D/P.P", cls = asset_cls })
  local settings = F.object({ AdaptiveTriggerData = { ToString = function() return "/Game/D/P.P" end, IsValid = function() return false end } }, { path = "s", cls = F.class("Class /x", { { "AdaptiveTriggerData", "SoftObjectProperty" } }) })
  local loaded = false
  w.loads = 0
  w.ue = {
    FindFirstOf = function(c) if c == "IndianaPlayerController" then return w.pc end end,
    FindAllOf = function(c)
      if c == "IndianaWorldSettings" then return { w.ws } end
      if c == "AdaptiveTriggerDataAsset" and loaded then return { asset } end
      return {}
    end,
    StaticFindObject = function(p) if p:find("Default__AdaptiveTriggerSettings", 1, true) then return settings end end,
    LoadAsset = function(p) w.loads = w.loads + 1; loaded = true end,
  }
  w.set_paused = function(v) w.ws = F.object({ PauserPlayerState = v and w.pauser or null }, { path = "IndianaWorldSettings /ws", cls = ws_cls }) end
  return w
end

do
  clock_now = 1000
  local w = world()
  run(w.ue, { config = { probe = false, glyphs = false } })
  H.eq(env.raised, nil, "loads with a fake world")
  ticks(8, 0.25)       -- t = 1002: no stage is active yet
  H.eq(#lines(), 0, "nothing is sent before the first stage activates"); H.eq(w.loads, 0, "no LoadAsset before the data stage")
  ticks(16, 0.25)      -- t = 1006: the data stage (5 s) is active, triggers (10 s) is not
  H.eq(w.loads, 2, "the data stage loads each asset once: triggers from its settings pointer, the light bar from its known path")
  H.truthy(next(env.files) ~= nil, "and writes a data report")
  local data_report = false
  for p, content in pairs(env.files) do if p:find("ow2ds_data_1.txt", 1, true) and content:find("SemiAutomatic", 1, true) then data_report = true end end
  H.truthy(data_report, "the data report holds the converted profiles")
  H.eq(#lines(), 0, "triggers are not active yet")
  ticks(24, 0.25)      -- t = 1012: triggers active (10 s); one group per tick, so give it a few ticks
  local joined = table.concat(env.written)
  H.truthy(joined:find("trigger right weapon 4 6 6\n", 1, true), "main fire profile reaches the right trigger")
  H.truthy(joined:find("trigger left feedback 3 2\n", 1, true), "alternative profile reaches the left trigger")
  H.truthy(joined:find("hello 1\n", 1, true), "hello on connect")
  for line in joined:gmatch("[^\n]+") do H.truthy(H.valid_line(line), "valid: " .. line) end
  local n = #env.written
  ticks(8, 0.25)
  H.eq(table.concat(env.written, "", n + 1):find("trigger", 1, true), nil, "no duplicate trigger lines")
  -- the release stage (15 s) is not active yet at t = 1014: a reload is not seen
  w.reloading = true
  ticks(4, 0.25)
  H.eq(table.concat(env.written, "", n + 1):find("trigger", 1, true), nil, "release is not active before its stage")
  ticks(16, 0.25)      -- t = 1022: release active
  H.truthy(table.concat(env.written, "", n + 1):find("trigger right off\n", 1, true), "a reload releases the trigger once the release stage is active")
  n = #env.written
  w.reloading = false; ticks(8, 0.25)
  H.truthy(table.concat(env.written, "", n + 1):find("trigger right weapon 4 6 6\n", 1, true), "and it comes back when the reload ends")
  n = #env.written
  w.set_paused(true); w.ue.FindAllOf = (function(old) return function(c) if c == "IndianaWorldSettings" then return { w.ws } end return old(c) end end)(w.ue.FindAllOf)
  ticks(8, 0.25)
  H.truthy(table.concat(env.written, "", n + 1):find("trigger right off\n", 1, true), "pause releases the triggers")
  local stages = {}
  for _, m in ipairs(env.printed) do local s = m:match("stage active: (%w+)"); if s then stages[#stages + 1] = s end end
  ticks(8, 0.25)
  stages = {}
  for _, m in ipairs(env.printed) do local s = m:match("stage active: (%w+)"); if s then stages[#stages + 1] = s end end
  H.list_eq(stages, { "data", "triggers", "release", "lightbar" }, "enabled stages activate in order (glyphs is off in this config)")
  H.eq(crumb(), "idle", "breadcrumb idle between polls")
end

-- 5. a stage's flag switches it off and the others still run -------------------------------------------------------------------
do
  clock_now = 1000
  local w = world()
  run(w.ue, { config = { probe = false, glyphs = false, triggers = false } })
  ticks(120, 0.25)
  H.eq(#env.written > 0 and table.concat(env.written):find("trigger right weapon", 1, true) or nil, nil, "triggers off: no weapon profile is sent")
  H.eq(w.loads, 2, "but the data stage still ran, loading both assets")
end

-- 6. order of a run: probe report closed first, the swap a few seconds later, F7 restores -----------------------------------------
do
  clock_now = 1000
  local events = {}
  local icons_cls = F.class("Class /Script/Arkansas.IndianaUIControllerIconsData", {})
  local xbox = F.object({}, { path = "IndianaUIControllerIconsData /Game/UI/ControllerIcons/XboxOneControllerIcons.XboxOneControllerIcons", cls = icons_cls })
  local sony = F.object({}, { path = "IndianaUIControllerIconsData /Game/UI/ControllerIcons/SonyControllerIcons.SonyControllerIcons", cls = icons_cls })
  local holder = F.object({ XboxControllerData = xbox, SonyControllerData = sony }, { path = "GlobalUIData /Game/UI/GlobalUIData.GlobalUIData",
    cls = F.class("Class /Script/Arkansas.GlobalUIData", { { "XboxControllerData", "ObjectProperty" }, { "SonyControllerData", "ObjectProperty" } }), on_write = function() events[#events + 1] = "WRITE" end })
  local w = world()
  local pc_present = false
  local binds = {}
  local ue = {
    FindFirstOf = function(c) if c == "IndianaPlayerController" and pc_present then return w.pc end end,
    FindAllOf = function() return {} end,
    StaticFindObject = function(p)
      if p == "/Game/UI/GlobalUIData.GlobalUIData" then return holder end
      if p:find("XboxOneControllerIcons", 1, true) then return xbox end
      if p:find("SonyControllerIcons", 1, true) then return sony end
    end,
    Key = { F7 = 118, F8 = 119 },
    RegisterKeyBind = function(key, cb) binds[key] = cb end,
  }
  run(ue, { config = { probe = true, glyphs = true, probe_path = "R/ow2ds_probe.txt" } })
  H.eq(env.raised, nil, "loads with probe and glyphs on")
  H.truthy(binds[118] and binds[119], "F7 and F8 are bound")
  local function pump(n, step)
    local before = #env.events
    ticks(n, step)
    for i = before + 1, #env.events do events[#events + 1] = env.events[i] end
  end
  pump(40, 1)          -- 40 s in the menu: nothing
  H.eq(holder.XboxControllerData, xbox, "icons untouched in the menu"); H.eq(#events, 0, "no write and no report in the menu")
  pc_present = true
  pump(10, 1)          -- gameplay starts; the 20 s timer runs
  H.eq(holder.XboxControllerData, xbox, "nothing 10 s after the controller appeared")
  pump(11, 1)          -- 21 s: probe report written and closed
  local function pos(name) for i, e in ipairs(events) do if e:find(name, 1, true) then return i end end end
  H.truthy(env.files["R/ow2ds_probe.txt"], "the probe report was written"); H.truthy(pos("CLOSE R/ow2ds_probe.txt"), "and closed")
  H.eq(pos("WRITE"), nil, "no write in the tick of the probe")
  pump(3, 1)
  H.eq(pos("WRITE"), nil, "no write 3 s after the probe")
  pump(4, 1)
  H.truthy(pos("WRITE"), "the swap runs a few seconds after the probe report")
  H.eq(holder.XboxControllerData, sony, "swapped")
  H.truthy(env.files["R/ow2ds_glyphs_1.txt"], "glyph report written beside the probe report")
  H.truthy(env.files["R/ow2ds_probe.txt"]:find("reason: automatic", 1, true), "the probe says it was automatic")
  binds[118](); H.eq(holder.XboxControllerData, xbox, "F7 restores")
  binds[118](); H.eq(holder.XboxControllerData, sony, "F7 again swaps")
  binds[119](); H.truthy(env.files["R/ow2ds_probe_2.txt"], "F8 writes a second, numbered report")
  H.eq(crumb(), "idle", "breadcrumb idle at the end")
end

-- 7. pipe absent: no raise, retries throttled ---------------------------------------------------------------------------------------
do
  clock_now = 1000
  local w = world()
  run(w.ue, { config = { probe = false, glyphs = false }, no_pipe = true })
  H.truthy(pcall(ticks, 400, 0.25), "ticks with the pipe absent")
  H.truthy(env.opens <= 120, "retries are throttled to about one a second (opens=" .. env.opens .. ")")
end

io.open, _G.print, os.clock, _G.loadfile = real_open, real_print, real_clock, real_loadfile
H.done("main")
