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
  if stubs.ExecuteInGameThread == nil then _G.ExecuteInGameThread = function(f) f() end end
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
for _, s in ipairs(env.printed) do
  -- the one deliberate warning: there is no data file and in-game loading is off
  if not s:find("no data source", 1, true) then H.eq(s:find("warn:") or s:find("error:"), nil, "quiet: " .. s) end
end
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

-- 4. a world with a player, a weapon, and data from the local file ---------------------------------------------------------------
local DATA_FILE = [[
return { format = 1,
  triggers = { common = { [5] = { MainFireProfile = { ProfileType = 4, WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 },
                                  AlternativeFireProfile = { ProfileType = 2, FeedbackPosition = 3, FeedbackStrength = 2 } } }, custom = {} },
  lightbar = { DefaultColour = { R = 9, G = 8, B = 7 }, LightBarStates = {} } }
]]
local function world()
  local w = { reloading = false, empty = false }
  local wm = F.class("Class /Script/Arkansas.WeaponMode", {})
  local fm = F.class("Class /Script/Arkansas.FireMode", { { "FireMode", "EnumProperty" } }, F.class("Class /Script/Arkansas.RangedMode", {}, wm))
  local mode_cls = F.class("BlueprintGeneratedClass /Game/FireMode_Handgun.FireMode_Handgun_C", {}, fm)
  local weapon_cls = F.class("Class /Script/Arkansas.Weapon", { { "Name", "StructProperty" }, { "PrimaryMode", "ObjectProperty" } }, nil, { "IsReloading", "IsHolstered", "IsEmptyAndNeedsReload" })
  local equip_cls = F.class("Class /Script/Arkansas.EquipmentComponent", { { "EquippedWeapon", "ObjectProperty" } }, nil, { "IsUsingNRayScanner", "IsGadgetActivated" })
  local pawn_cls = F.class("Class /Game/Pawn.Pawn_C", { { "EquipmentComponent", "ObjectProperty" } })
  local pc_cls = F.class("Class /Game/PC.PC_C", { { "Pawn", "ObjectProperty" } })
  w.weapon = F.object({ Name = { StringTableID = 1, StringID = 1, StringTableName = "None" }, PrimaryMode = F.object({ FireMode = 4 }, { path = "FireMode_Handgun_C /m", cls = mode_cls }),
    IsReloading = function() return w.reloading end, IsHolstered = function() return false end, IsEmptyAndNeedsReload = function() return w.empty end },
    { path = "Weapon_PI_C /w", cls = weapon_cls })
  w.new_pc = function(name)
    return F.object({ Pawn = F.object({ EquipmentComponent = F.object({ EquippedWeapon = w.weapon }, { path = "Eq /e", cls = equip_cls }) }, { path = "Pawn /p", cls = pawn_cls }) }, { path = name, cls = pc_cls })
  end
  w.pc = w.new_pc("IndianaPlayerController_BP_C /Game/Maps/L.L:PersistentLevel.PC_1")
  w.pc_present = true
  w.loads, w.find_all_calls, w.touched_world_settings = 0, 0, false
  w.ue = {
    FindFirstOf = function(c) if c == "IndianaPlayerController" and w.pc_present then return w.pc end end,
    FindAllOf = function(c)
      w.find_all_calls = w.find_all_calls + 1
      if c == "IndianaWorldSettings" then w.touched_world_settings = true end
      return {}
    end,
    StaticFindObject = function() end,
    LoadAsset = function(p) w.loads = w.loads + 1 end,
  }
  return w
end
local DATA_PATH_KEY = (arg[0]:match("^(.*)[/\\]") or ".") .. "/../OW2DualSense/Scripts/ow2ds_data.lua"
local FEEL_PATH_KEY = (arg[0]:match("^(.*)[/\\]") or ".") .. "/../OW2DualSense/Scripts/ow2ds_feel.lua"

-- the per-weapon feel table: read with the flag on, reported, never read with it off
for _, case in ipairs{
  { flag = true, file = 'return { format = 1, weapons = { ["7:99"] = { mode = "automatic", interval = 100, amp = 4 } } }', want = "feel: loaded 1 weapons" },
  { flag = true, file = 'return { format = 1, weapons = { ["7:99"] = { mode = "fast" } } }', want = "is invalid and was not used" },
  { flag = true, file = nil, want = "no ow2ds_feel.lua beside config.lua" },
  { flag = false, file = 'return { format = 1, weapons = {} }', want = nil },
} do
  clock_now = 1000
  local w = world()
  run(w.ue, { config = { probe = false, glyphs = false, trigger_feel = case.flag }, files = { [DATA_PATH_KEY] = DATA_FILE, [FEEL_PATH_KEY] = case.file } })
  ticks(24, 0.25)
  local found = false
  for _, m in ipairs(env.printed) do if m:find("feel:", 1, true) and (case.want == nil or m:find(case.want, 1, true)) then found = true end end
  H.eq(found, case.want ~= nil, ("feel file (flag %s): %s"):format(tostring(case.flag), tostring(case.want)))
end

do
  clock_now = 1000
  local w = world()
  run(w.ue, { config = { probe = false, glyphs = false }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  H.eq(env.raised, nil, "loads with a fake world")
  ticks(8, 0.25)       -- t = 1002: no stage is active yet
  H.eq(#lines(), 0, "nothing is sent before the first stage activates")
  ticks(16, 0.25)      -- t = 1006: the data stage (5 s) is active
  local data_report = false
  for p, content in pairs(env.files) do if p:find("ow2ds_data_1.txt", 1, true) and content:find("SemiAutomatic", 1, true) then data_report = true end end
  H.truthy(data_report, "the data stage read the local file and wrote a data report")
  local from_file = false
  for _, m in ipairs(env.printed) do if m:find("loaded from", 1, true) and m:find("1 common and 0 custom", 1, true) then from_file = true end end
  H.truthy(from_file, "and logged what it found")
  H.eq(w.loads, 0, "the game was never asked to load an asset: the file is the first source")
  H.eq(#lines(), 0, "triggers are not active yet")
  ticks(24, 0.25)      -- t = 1012: triggers active (10 s); the world settled at 5 s
  local joined = table.concat(env.written)
  H.truthy(joined:find("trigger right weapon 4 6 6\n", 1, true), "main fire profile reaches the right trigger")
  H.truthy(joined:find("trigger left feedback 3 2\n", 1, true), "alternative profile reaches the left trigger")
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
  w.empty = true; ticks(8, 0.25)
  local after = table.concat(env.written, "", n + 1)
  H.truthy(after:find("trigger right off\n", 1, true), "an empty magazine releases the fire trigger"); H.eq(after:find("trigger left off", 1, true), nil, "but not the aim trigger")
  w.empty = false; ticks(8, 0.25)
  H.eq(w.touched_world_settings, false, "the world settings are never looked up (pause is not read)")
  -- a level load: the controller is a different object. Nothing but finding it is read for the settle period, and the triggers are released.
  n = #env.written
  local old_find_all = w.find_all_calls
  w.pc = w.new_pc("IndianaPlayerController_BP_C /Game/Maps/L2.L2:PersistentLevel.PC_2")
  local reads = 0
  local reads_obj = w.pc
  ticks(4, 0.25)       -- 1 s after the change
  H.truthy(table.concat(env.written, "", n + 1):find("trigger right off\n", 1, true), "released while the world settles")
  n = #env.written
  ticks(24, 0.25)      -- 6 s later
  H.truthy(table.concat(env.written, "", n + 1):find("trigger right weapon 4 6 6\n", 1, true), "and restored once the controller has been stable for the settle period")
  -- the controller disappears (a loading screen)
  n = #env.written
  w.pc_present = false; ticks(8, 0.25)
  H.truthy(table.concat(env.written, "", n + 1):find("trigger right off\n", 1, true), "released when there is no controller")
  w.pc_present = true; ticks(40, 0.25)
  H.truthy(table.concat(env.written, "", n + 1):find("trigger right weapon 4 6 6\n", 1, true), "back after it returns and settles")
  local stages = {}
  for _, m in ipairs(env.printed) do local s = m:match("stage active: (%w+)"); if s then stages[#stages + 1] = s end end
  H.list_eq(stages, { "data", "triggers", "release", "lightbar", "pause", "rechamber" }, "enabled stages activate in order (glyphs is off in this config)")
  H.eq(crumb(), "idle", "breadcrumb idle between polls")
end

-- 4b. while the world settles, no object below the controller is touched
do
  clock_now = 1000
  local w = world()
  local touched = {}
  local real_pawn_cls = w.pc
  -- a controller whose members record every index
  local base_pc = w.pc
  w.pc = setmetatable({}, { __index = function(_, k) touched[#touched + 1] = k; return base_pc[k] end })
  run(w.ue, { config = { probe = false, glyphs = false, settle_seconds = 5 }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(36, 0.25)      -- t = 1009; stages are active from 1010 so nothing reads below the controller yet
  local before = #touched
  local others = {}
  for _, k in ipairs(touched) do if k ~= "IsValid" and k ~= "GetFullName" then others[#others + 1] = k end end
  H.list_eq(others, {}, "while settling, only the controller's validity and name are read")
end

-- 4c. a conversation releases the triggers, pauses the haptics and holds the light bar; its end undoes all three
do
  clock_now = 1000
  local w = world()
  local anim_cls = F.class("Class /Script/Arkansas.FPVAnimInstance", { { "bIsInConversation", "BoolProperty" }, { "bIsInPlayerConversation", "BoolProperty" }, { "bIsInTerminalConversation", "BoolProperty" } })
  local skel_cls = F.class("Class /Script/Engine.SkeletalMeshComponent", { { "AnimScriptInstance", "ObjectProperty" } })
  local equip_cls = F.class("Class /Script/Arkansas.EquipmentComponent", { { "EquippedWeapon", "ObjectProperty" } }, nil, { "IsUsingNRayScanner", "IsGadgetActivated" })
  local pawn_cls = F.class("Class /Game/Pawn.Pawn_C", { { "EquipmentComponent", "ObjectProperty" }, { "FPVMesh", "ObjectProperty" }, { "Mesh", "ObjectProperty" } })
  local pc_cls = F.class("Class /Game/PC.PC_C", { { "Pawn", "ObjectProperty" } })
  local anim_data = setmetatable({}, { __index = function(_, k) if k == "bIsInConversation" then return w.conv elseif k == "bIsInPlayerConversation" then return w.pconv end end })
  local anim = F.object(anim_data, { path = "ARK_P1P_AnimBP_C /a", cls = anim_cls })
  local fpv = F.object({ AnimScriptInstance = anim }, { path = "FPVMesh /f", cls = skel_cls })
  local pawn = F.object({ EquipmentComponent = F.object({ EquippedWeapon = w.weapon }, { path = "Eq /e", cls = equip_cls }), FPVMesh = fpv }, { path = "Pawn /p", cls = pawn_cls })
  w.pc = F.object({ Pawn = pawn }, { path = "IndianaPlayerController_BP_C /Game/Maps/L.L:PersistentLevel.PC_1", cls = pc_cls })
  run(w.ue, { config = { probe = false, glyphs = false }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(160, 0.25)     -- 40 s: every stage is active and the world has settled
  H.truthy(table.concat(env.written, ""):find("trigger right weapon 4 6 6\n", 1, true), "playing: the trigger is armed")
  H.eq(table.concat(env.written, ""):find("haptics", 1, true), nil, "playing: no haptics line")
  local n = #env.written
  -- T37: bIsInConversation is set through ordinary play on PC; on its own it must leave the trigger armed.
  w.conv = true; ticks(12, 0.25)
  local got = table.concat(env.written, "", n + 1)
  H.eq(got:find("trigger right off\n", 1, true), nil, "bIsInConversation alone keeps the trigger armed")
  H.eq(got:find("haptics pause\n", 1, true), nil, "and the haptics running")
  n = #env.written
  w.pconv = true; ticks(12, 0.25)
  got = table.concat(env.written, "", n + 1)
  H.truthy(got:find("trigger right off\n", 1, true), "a conversation releases the trigger")
  H.truthy(got:find("haptics pause\n", 1, true), "and pauses the haptics")
  local said = false
  for _, m in ipairs(env.printed) do if m:find("info: hold starts: pause", 1, true) then said = true end end
  H.truthy(said, "the hold is logged at info by name")
  n = #env.written
  w.conv, w.pconv = false, false; ticks(12, 0.25)
  got = table.concat(env.written, "", n + 1)
  H.truthy(got:find("trigger right weapon 4 6 6\n", 1, true), "its end restores the trigger")
  H.truthy(got:find("haptics resume\n", 1, true), "and the haptics")
  said = false
  for _, m in ipairs(env.printed) do if m:find("info: hold ends: pause", 1, true) then said = true end end
  H.truthy(said, "its end is logged too")
end

-- 4c2. T39: pause = "observe" reads the flags and sends nothing; trace = true records the reads, what observe
-- would have sent, and a MARK when the marker key is pressed (the key only sets a flag; the poll writes it)
do
  clock_now = 1000
  local w = world()
  local anim_cls = F.class("Class /Script/Arkansas.FPVAnimInstance", { { "bIsInConversation", "BoolProperty" }, { "bIsInPlayerConversation", "BoolProperty" }, { "bIsInTerminalConversation", "BoolProperty" } })
  local skel_cls = F.class("Class /Script/Engine.SkeletalMeshComponent", { { "AnimScriptInstance", "ObjectProperty" } })
  local equip_cls = F.class("Class /Script/Arkansas.EquipmentComponent", { { "EquippedWeapon", "ObjectProperty" } }, nil, { "IsUsingNRayScanner", "IsGadgetActivated" })
  local pawn_cls = F.class("Class /Game/Pawn.Pawn_C", { { "EquipmentComponent", "ObjectProperty" }, { "FPVMesh", "ObjectProperty" }, { "Mesh", "ObjectProperty" } })
  local pc_cls = F.class("Class /Game/PC.PC_C", { { "Pawn", "ObjectProperty" } })
  local anim_data = setmetatable({}, { __index = function(_, k) if k == "bIsInPlayerConversation" then return w.pconv == true end end })
  local anim = F.object(anim_data, { path = "ARK_P1P_AnimBP_C /a", cls = anim_cls })
  local fpv = F.object({ AnimScriptInstance = anim }, { path = "FPVMesh /f", cls = skel_cls })
  local pawn = F.object({ EquipmentComponent = F.object({ EquippedWeapon = w.weapon }, { path = "Eq /e", cls = equip_cls }), FPVMesh = fpv }, { path = "Pawn /p", cls = pawn_cls })
  w.pc = F.object({ Pawn = pawn }, { path = "IndianaPlayerController_BP_C /Game/Maps/L.L:PersistentLevel.PC_1", cls = pc_cls })
  local binds = {}
  local stubs = {}
  for k, v in pairs(w.ue) do stubs[k] = v end
  stubs.Key = { F6 = 117, F7 = 118, F8 = 119 }
  stubs.RegisterKeyBind = function(key, cb) binds[key] = cb end
  run(stubs, { config = { probe = false, glyphs = false, pause = "observe", trace = true }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  local function trace_text() for p, t in pairs(env.files) do if p:find("ow2ds_trace_1.txt", 1, true) then return t end end return nil end
  H.truthy(trace_text(), "trace = true writes ow2ds_trace_1.txt beside the reports")
  ticks(160, 0.25)
  H.truthy(table.concat(env.written, ""):find("trigger right weapon 4 6 6\n", 1, true), "playing: the trigger is armed")
  local n = #env.written
  w.pconv = true; ticks(12, 0.25)
  local got = table.concat(env.written, "", n + 1)
  H.eq(got:find("trigger right off\n", 1, true), nil, "observe: a conversation sends nothing")
  H.eq(got:find("haptics pause\n", 1, true), nil, "nor a haptics pause")
  local said = function(s) for _, m in ipairs(env.printed) do if m:find(s, 1, true) then return true end end return false end
  H.truthy(said("info: observe: hold starts: pause"), "the log says the pause would start")
  H.truthy(said("info: observe: would send: trigger right off"), "and what it would send")
  local t = trace_text()
  H.truthy(t:find("\tV\tpause.pconv\tbIsInPlayerConversation\tfalse\ttrue\n", 1, true), "the trace has the flag's change")
  H.truthy(t:find("\tWOULD\tobserve\twould send: trigger right off\n", 1, true), "and the line observe held back")
  H.truthy(binds[117], "the marker key is bound (F6)")
  local before = #trace_text()
  binds[117]()
  H.eq(#trace_text(), before, "the key handler writes nothing itself")
  ticks(1, 0.25)
  H.truthy(trace_text():find("\tMARK\t1\n", 1, true), "the next poll writes MARK 1")
  H.truthy(said("info: trace: MARK 1"), "and logs it")
end

-- 4d. a slow rechamber releases the fire trigger within a poll, and the click returns when the cycle ends
do
  clock_now = 1000
  local w = world()
  w.cycling = false
  local wm = F.class("Class /Script/Arkansas.WeaponMode", {})
  local fm = F.class("Class /Script/Arkansas.FireMode", { { "FireMode", "EnumProperty" }, { "bRequiresReChamberOnFire", "BoolProperty" }, { "ReChamberTime", "FloatProperty" },
    { "bUseAlternateADSRechamberTime", "BoolProperty" }, { "ADSRechamberTime", "FloatProperty" } }, F.class("Class /Script/Arkansas.RangedMode", {}, wm))
  local mode_cls = F.class("BlueprintGeneratedClass /Game/FireMode_LongGun.FireMode_LongGun_C", {}, fm)
  local weapon_cls = F.class("Class /Script/Arkansas.Weapon", { { "Name", "StructProperty" }, { "PrimaryMode", "ObjectProperty" } }, nil, { "IsReloading", "IsHolstered", "IsEmptyAndNeedsReload", "IsRechambering" })
  local equip_cls = F.class("Class /Script/Arkansas.EquipmentComponent", { { "EquippedWeapon", "ObjectProperty" } }, nil, { "IsUsingNRayScanner", "IsGadgetActivated" })
  local pawn_cls = F.class("Class /Game/Pawn.Pawn_C", { { "EquipmentComponent", "ObjectProperty" } })
  local pc_cls = F.class("Class /Game/PC.PC_C", { { "Pawn", "ObjectProperty" } })
  local weapon = F.object({ Name = { StringTableID = 1, StringID = 1, StringTableName = "None" },
    PrimaryMode = F.object({ FireMode = 4, bRequiresReChamberOnFire = true, ReChamberTime = 0.82, bUseAlternateADSRechamberTime = false, ADSRechamberTime = 0 }, { path = "FireMode_LongGun_C /m", cls = mode_cls }),
    IsReloading = function() return false end, IsHolstered = function() return false end, IsEmptyAndNeedsReload = function() return false end,
    IsRechambering = function() return w.cycling end }, { path = "Weapon_MR_Tactical_C /w", cls = weapon_cls })
  w.pc = F.object({ Pawn = F.object({ EquipmentComponent = F.object({ EquippedWeapon = weapon }, { path = "Eq /e", cls = equip_cls }) }, { path = "Pawn /p", cls = pawn_cls }) },
    { path = "IndianaPlayerController_BP_C /Game/Maps/L.L:PersistentLevel.PC_1", cls = pc_cls })
  run(w.ue, { config = { probe = false, glyphs = false }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(180, 0.25)     -- 45 s: every stage is active
  H.truthy(table.concat(env.written, ""):find("trigger right weapon 4 6 6\n", 1, true), "ready: the trigger is armed")
  local n = #env.written
  w.cycling = true; ticks(2, 0.25)
  H.truthy(table.concat(env.written, "", n + 1):find("trigger right off\n", 1, true), "within two ticks of a rechamber the fire trigger is released")
  n = #env.written
  w.cycling = false; ticks(2, 0.25)
  H.truthy(table.concat(env.written, "", n + 1):find("trigger right weapon 4 6 6\n", 1, true), "and the click is back within two ticks of the cycle's end")
end

-- 5. a stage's flag switches it off and the others still run; in-game loading is off unless asked for ------------------------------
do
  clock_now = 1000
  local w = world()
  run(w.ue, { config = { probe = false, glyphs = false, triggers = false }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(120, 0.25)
  H.eq(#lines() > 0 and table.concat(env.written):find("trigger right weapon", 1, true) or nil, nil, "triggers off: no weapon profile is sent")
  -- no file and the flag off: a clear warning, no LoadAsset
  clock_now = 1000
  w = world()
  run(w.ue, { config = { probe = false, glyphs = false } })
  ticks(60, 0.25)
  H.eq(w.loads, 0, "no file and load_assets_in_game off: LoadAsset is never called")
  local warned = false
  for _, m in ipairs(env.printed) do if m:find("no data source", 1, true) then warned = true end end
  H.truthy(warned, "and the log says there is no data source")
  -- an invalid file is reported with the path of the field, and not used
  clock_now = 1000
  w = world()
  run(w.ue, { config = { probe = false, glyphs = false }, files = { [DATA_PATH_KEY] = "return { format = 1, triggers = { common = { [5] = { MainFireProfile = { ProfileType = 99 } } } } }" } })
  ticks(60, 0.25)
  local bad = false
  for _, m in ipairs(env.printed) do if m:find("triggers.common[5].MainFireProfile.ProfileType", 1, true) then bad = true end end
  H.truthy(bad, "an invalid data file is not used and the log names the field")
  -- trigger_feel (on since T43) still describes the fire mode, which comes from the game, not the file.
  local profiles = 0
  for _, l in ipairs(lines()) do if l:find("^trigger ") then profiles = profiles + 1 end end
  H.eq(profiles, 0, "no trigger profile sent from invalid data")
  -- the flag on and no file: the game is asked
  clock_now = 1000
  w = world()
  run(w.ue, { config = { probe = false, glyphs = false, load_assets_in_game = true } })
  ticks(60, 0.25)
  H.truthy(w.loads >= 1, "load_assets_in_game on and no file: LoadAsset is called")
  -- a valid file wins over the flag
  clock_now = 1000
  w = world()
  run(w.ue, { config = { probe = false, glyphs = false, load_assets_in_game = true }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(60, 0.25)
  H.eq(w.loads, 0, "a valid file means LoadAsset is never called, even with the flag on")
end

-- 6. order of a run: the swap at the first poll, the probe 20 s after the settled player, F7 restores -----------------------------------------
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
  run(ue, { config = { probe = true, glyphs = true, probe_path = "R/ow2ds_probe.txt" }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  H.eq(env.raised, nil, "loads with probe and glyphs on")
  H.truthy(binds[118] and binds[119], "F7 and F8 are bound")
  local function pump(n, step)
    local before = #env.events
    ticks(n, step)
    for i = before + 1, #env.events do events[#events + 1] = env.events[i] end
  end
  -- The swap no longer waits for the player, the probe or a stage delay: it runs at the first poll.
  pump(2, 0.25)
  H.eq(holder.XboxControllerData, sony, "swapped within the first polls, in the menu")
  H.truthy(env.files["R/ow2ds_glyphs_1.txt"], "glyph report written beside the probe report")
  H.eq(env.files["R/ow2ds_probe.txt"], nil, "no probe report in the menu")
  local writes = 0; for _, e in ipairs(events) do if e:find("WRITE", 1, true) then writes = writes + 1 end end
  H.truthy(#env.printed > 0, "logged")
  local timed = false; for _, m in ipairs(env.printed) do if m:find("swap in place", 1, true) then timed = true end end
  H.truthy(timed, "time from mod start to the swap is logged")
  pump(40, 1)          -- 40 s in the menu: only read-only checks
  H.eq(holder.XboxControllerData, sony, "still swapped")
  holder.XboxControllerData = xbox   -- the game puts the Xbox data back on the level change
  pc_present = true
  pump(2, 0.25)    -- the change is seen in the first tick, the check runs at the start of the next
  H.eq(holder.XboxControllerData, sony, "re-applied at once on the level change, without waiting for the settle period")
  pump(10, 1)          -- gameplay: the world settles for 5 s, then the 20 s timer runs
  pump(14, 1)          -- still inside settle + 20 s
  H.eq(env.files["R/ow2ds_probe.txt"], nil, "the probe timer starts when the world has settled, not when the controller appears")
  pump(3, 1)           -- probe report written and closed
  local function pos(name) for i, e in ipairs(events) do if e:find(name, 1, true) then return i end end end
  H.truthy(env.files["R/ow2ds_probe.txt"], "the probe report was written"); H.truthy(pos("CLOSE R/ow2ds_probe.txt"), "and closed")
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

-- 8. the game's own toggles: never looked up by default; with the flag, followed once changed ----------------------------------
do
  local gus_cls = F.class("Class /Script/Arkansas.IndianaGameUserSettings",
    { { "bControllerAdaptiveTriggersEnabled", "BoolProperty" }, { "bControllerLightBarEnabled", "BoolProperty" }, { "bControllerRumbleEnabled", "BoolProperty" } })
  local values = { bControllerRumbleEnabled = true, bControllerAdaptiveTriggersEnabled = false, bControllerLightBarEnabled = false }
  local gus = F.object(values, { path = "IndianaGameUserSettings /Engine/Transient.IndianaGameUserSettings_1", cls = gus_cls })
  local function with_settings(w, asked)
    local old = w.ue.FindAllOf
    w.ue.FindAllOf = function(c)
      if c == "IndianaGameUserSettings" then asked.n = asked.n + 1; return { gus } end
      return old(c)
    end
  end

  clock_now = 1000
  local w, asked = world(), { n = 0 }
  with_settings(w, asked)
  run(w.ue, { config = { glyphs = false }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(200, 0.25)
  H.eq(asked.n, 0, "off by default: the settings object is never looked up")

  clock_now = 1000
  w, asked = world(), { n = 0 }
  with_settings(w, asked)
  run(w.ue, { config = { glyphs = false, game_settings = true }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(120, 0.25)     -- 30 s: the stage (25 s) is active and has read the baseline
  H.truthy(asked.n > 0, "with the flag, the settings object is read")
  local function sent() return table.concat(env.written, "") end
  H.eq(sent():find("set game.", 1, true), nil, "the first reading is not sent")
  H.truthy(asked.n <= 4, "read every 2 s, not every poll (reads=" .. asked.n .. ")")
  values.bControllerAdaptiveTriggersEnabled = true
  ticks(12, 0.25)
  H.truthy(sent():find("set game.adaptive_triggers yes\n", 1, true), "a change in the game's menu is mirrored")
  values.bControllerAdaptiveTriggersEnabled = false
  ticks(12, 0.25)
  H.truthy(sent():find("set game.adaptive_triggers no\n", 1, true), "and so is turning it back off")
  H.eq(sent():find("set game.rumble", 1, true), nil, "an unchanged row is never sent")
  H.eq(crumb(), "idle", "breadcrumb idle")
end

-- 8b. T41: our menu rows: never looked up by default; with game_menu, sent once read and on change;
-- with "observe", read and logged, never sent ----------------------------------------------------------------
do
  local cls = F.class("BlueprintGeneratedClass /Game/UI/Menus/SettingsMenu/Subsystem/SettingsSubsystem.SettingsSubsystem_C", {},
    F.class("Class /Script/Arkansas.OwSettingsSubsystem", {},
      F.class("Class /Script/OEISettings.OEISettingsSubsystem", { { "RuntimeBoolSettings", "MapProperty" }, { "RuntimeFloatSettings", "MapProperty" } })))
  local rows = { trig = false, kick = 0.6 }
  local function tmap(get)
    return { Num = function() return #get() end, ForEach = function(_, cb)
      for _, e in ipairs(get()) do
        local k = { get = function() return { TagName = { ToString = function() return e[1] end } } end }
        local v = { get = function() return e[2] end }
        if cb(k, v) then return end
      end
    end }
  end
  local sub = F.object({
    RuntimeBoolSettings = tmap(function() return { { "OEIUserSetting.DualSense.TriggersEnabled", { bValue = rows.trig } } } end),
    RuntimeFloatSettings = tmap(function() return { { "OEIUserSetting.DualSense.ShotKickStrength", { Value = rows.kick } } } end),
  }, { path = "SettingsSubsystem_C /Engine/Transient.GameEngine_1:BP_GameInstance_C_1.SettingsSubsystem_C_1", cls = cls })
  local function with_sub(w, asked)
    local old = w.ue.FindAllOf
    w.ue.FindAllOf = function(c)
      if c == "SettingsSubsystem_C" or c == "OwSettingsSubsystem" then asked.n = asked.n + 1; return { sub } end
      return old(c)
    end
  end
  local function sent() return table.concat(env.written, "") end
  local said = function(s) for _, m in ipairs(env.printed) do if m:find(s, 1, true) then return true end end return false end

  clock_now = 1000
  local w, asked = world(), { n = 0 }
  with_sub(w, asked)
  run(w.ue, { config = { glyphs = false }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(240, 0.25)
  H.eq(asked.n, 0, "game_menu off by default: the settings subsystem is never looked up")

  clock_now = 1000
  w, asked = world(), { n = 0 }
  with_sub(w, asked)
  run(w.ue, { config = { glyphs = false, game_menu = true }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(200, 0.25)     -- 50 s: the stage (45 s) is active
  H.truthy(asked.n > 0, "with game_menu, the subsystem is read")
  H.truthy(asked.n <= 6, "read every 2 s, not every poll (reads=" .. asked.n .. ")")
  H.truthy(sent():find("set triggers.enabled no\n", 1, true), "the first reading of a row is sent")
  H.truthy(sent():find("set haptics.shot_kick_gain 0.6\n", 1, true), "and a float row")
  local n = #env.written
  ticks(12, 0.25)
  H.eq(table.concat(env.written, "", n + 1):find("set triggers", 1, true), nil, "unchanged rows are not sent again")
  rows.kick = 0.25; ticks(12, 0.25)
  H.truthy(sent():find("set haptics.shot_kick_gain 0.25\n", 1, true), "a change in the menu is sent")
  H.eq(crumb(), "idle", "breadcrumb idle")

  clock_now = 1000
  rows.kick = 0.6
  w, asked = world(), { n = 0 }
  with_sub(w, asked)
  run(w.ue, { config = { glyphs = false, game_menu = "observe" }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(200, 0.25)
  H.truthy(asked.n > 0, "observe: the subsystem is read")
  H.eq(sent():find("set triggers.enabled", 1, true), nil, "observe: nothing is sent")
  H.truthy(said("info: observe: would send: set triggers.enabled no"), "observe: the log says what would be sent")
end

-- T35: the give command. Off by default: nothing registered, nothing looked up.
do
  local ITEM = "/Game/Blueprints/WEAP/Class_MR/Tactical/Base/Weapon_MR_Tactical_BASE.Weapon_MR_Tactical_BASE_C"
  local SCRIPTS = "/Script/Arkansas.Default__Scripts"
  local function give_world()
    local w = world()
    w.registered, w.gave, w.looked = {}, {}, 0
    local scripts_cls = F.class("Class /Script/Arkansas.Scripts", {}, nil, { "GiveItemToPlayer" })
    local cdo = F.object({ GiveItemToPlayer = function(self, cls, n) w.gave[#w.gave + 1] = n end }, { path = "Scripts " .. SCRIPTS, cls = scripts_cls })
    local item = F.object({}, { path = "BlueprintGeneratedClass " .. ITEM, cls = F.class("Class /Script/CoreUObject.Class", {}) })
    w.ue.StaticFindObject = function(p) w.looked = w.looked + 1; if p == SCRIPTS then return cdo end if p == ITEM then return item end end
    w.ue.RegisterConsoleCommandHandler = function(name, cb) w.registered[name] = cb end
    return w
  end
  local function replies() local r = {}; return r, { Log = function(_, m) r[#r + 1] = m end } end

  clock_now = 1000
  local w = give_world()
  run(w.ue, { config = { glyphs = false }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(80, 0.25)
  H.eq(next(w.registered), nil, "dev_give off: no console command is registered")
  H.eq(w.looked, 0, "dev_give off: the item library is never looked up")

  clock_now = 1000
  w = give_world()
  run(w.ue, { config = { glyphs = false, dev_give = true }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  H.truthy(w.registered.ow2ds_give, "dev_give on: ow2ds_give is registered")
  H.eq(w.looked, 0, "registering reads nothing")
  local out, dev = replies()
  H.eq(w.registered.ow2ds_give("ow2ds_give tactical_rifle", { "tactical_rifle" }, dev), true, "the handler claims the command")
  H.eq(#w.gave, 0, "before the world has settled nothing is given")
  ticks(80, 0.25)
  w.registered.ow2ds_give("ow2ds_give tactical_rifle 2", { "tactical_rifle", "2" }, dev)
  H.eq(#w.gave, 1, "once the world is ready the item is given"); H.eq(w.gave[1], 2, "with the count")
  w.registered.ow2ds_give("ow2ds_give nonsense", { "nonsense" }, dev)
  H.eq(#w.gave, 1, "an unknown name gives nothing"); H.truthy(#out >= 2, "the console is told")
  H.eq(crumb(), "idle", "breadcrumb idle after a give")

  -- without a game-thread hop the command is not offered at all, rather than run on an unknown thread
  clock_now = 1000
  w = give_world(); w.ue.ExecuteInGameThread = false
  run({ FindFirstOf = w.ue.FindFirstOf, FindAllOf = w.ue.FindAllOf, StaticFindObject = w.ue.StaticFindObject, LoopAsync = function(ms, cb) env.loop = cb end,
    RegisterConsoleCommandHandler = w.ue.RegisterConsoleCommandHandler, ExecuteInGameThread = false }, { config = { glyphs = false, dev_give = true }, files = { [DATA_PATH_KEY] = DATA_FILE } })
  ticks(80, 0.25)
  H.eq(w.registered.ow2ds_give, nil, "no ExecuteInGameThread: the command is not registered")
  H.eq(#w.gave, 0, "and nothing is given")
  local warned = false; for _, l in ipairs(env.printed) do if l:find("not registered", 1, true) then warned = true end end
  H.truthy(warned, "the log says why")
end

io.open, _G.print, os.clock, _G.loadfile = real_open, real_print, real_clock, real_loadfile
H.done("main")
