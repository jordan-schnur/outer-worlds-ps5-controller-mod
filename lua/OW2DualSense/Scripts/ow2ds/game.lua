-- UE4SS-facing reader. A bad access kills the game and pcall cannot catch it, so this file
-- (1) touches only names the SDK headers define (names.lua says where each came from),
-- (2) writes a breadcrumb before every kind of access (breadcrumb.lua) and skips any step that
--     killed a previous run,
-- (3) re-resolves every object handle on each poll and never keeps one across polls,
-- (4) reads the two data assets once into plain Lua tables and never touches them again,
-- (5) reads a property only after checking it is in the object's reflected property list, and calls
--     a function only if it is in the allowlist in names.lua and in the class's reflected function list.
local names = require("ow2ds.names")
local modes = require("ow2ds.modes")
local datatables = require("ow2ds.datatables")
local feel = require("ow2ds.feel")
local rechamber = require("ow2ds.rechamber")
local lightbar = require("ow2ds.lightbar")
local signals = require("ow2ds.signals")
local menu_rows = require("ow2ds.menu_rows")

local M = {}

-- UE4SS v4.0.0-40 returns a non-nil placeholder, printing as "TrivialObject: <address>", when a
-- property that does not exist is read. A value is real unless it is nil, that placeholder, or an
-- object that says it is invalid (keep_invalid accepts the latter, for unloaded references).
function M.is_real(v, keep_invalid)
  if v == nil then return false end
  local t = type(v)
  if t ~= "userdata" and t ~= "table" then return true end
  local ok, s = pcall(tostring, v)
  if ok and type(s) == "string" and s:find("^TrivialObject") then return false end
  if keep_invalid then return true end
  local vok, valid = pcall(function() return v:IsValid() end)
  if vok and valid == false then return false end
  return true
end

local MAX_MAP_ENTRIES = 600
local LOAD_RETRY_SECONDS = 30
local MAX_LOAD_ATTEMPTS = 10

-- A feature flag that makes its reads: on, or "observe" (read, log what it would send, send nothing).
-- The pause flags, by step id and member. The third field says whether the flag may hold the pause.
-- bIsInConversation is set through ordinary play on PC about a second after each spawn (ow2ds.log and
-- UE4SS.log, 2026-12-12, T37), which held both triggers off and the haptics paused for whole sessions.
-- It is still read and logged by name, so a later session can tell whether it ever follows a real
-- conversation.
M.CONVERSATION_FLAGS = {
  { "pause.conv", "bIsInConversation", false }, { "pause.pconv", "bIsInPlayerConversation", true },
  { "pause.tconv", "bIsInTerminalConversation", true },
}
M.CINEMATIC_FLAG = { "pause.cine", "bIsInCinematicMode", true }

-- The pause decision from the flag values read this poll ({ member = value }), shared with the trace
-- replay (lua/tests/replay.lua). Returns known (any flag read as a boolean), paused, the members that
-- hold it, and the members that are set but do not hold.
function M.pause_decision(values, cinematic)
  local known, any, why, unused = false, false, {}, {}
  local flags = {}
  for _, f in ipairs(M.CONVERSATION_FLAGS) do flags[#flags + 1] = f end
  if cinematic then flags[#flags + 1] = M.CINEMATIC_FLAG end
  for _, f in ipairs(flags) do
    local v = values[f[2]]
    if type(v) == "boolean" then
      known = true
      if v then
        if f[3] then any = true; why[#why + 1] = f[2] else unused[#unused + 1] = f[2] end
      end
    end
  end
  return known, any, why, unused
end

local function reads(v) return v == true or v == "observe" end

-- How a read's result appears in the signal trace. Objects by class and short name only: the two
-- name lookups are the only calls made on them, and nothing behind them is read. Plain tables (struct
-- fields, class chains, lists) are spelled out, short.
-- Long enough for a weapon mode's class chain, so the recording can carry the melee/ranged decision.
local MAX_TRACE_TEXT = 600
function M.trace_text(v, status)
  if v == nil then return status and ("nil (" .. tostring(status) .. ")") or "nil" end
  local t = type(v)
  if t == "number" then
    if v == math.floor(v) and math.abs(v) < 1e15 then return ("%d"):format(v) end
    return ("%.9g"):format(v)
  end
  if t == "boolean" then return tostring(v) end
  if t == "string" then return v:sub(1, MAX_TRACE_TEXT) end
  if t == "table" and getmetatable(v) == nil then
    local parts = {}
    if #v > 0 then
      -- A list of objects (an object lookup) is counted, not named: no call per element.
      for i = 1, #v do
        local et = type(v[i])
        if et == "userdata" or (et == "table" and getmetatable(v[i]) ~= nil) then return ("[%d objects]"):format(#v) end
      end
      for i = 1, #v do parts[#parts + 1] = M.trace_text(v[i]) end
      return ("[%s]"):format(table.concat(parts, ",")):sub(1, MAX_TRACE_TEXT)
    end
    local ks = {}
    for k in pairs(v) do ks[#ks + 1] = tostring(k) end
    table.sort(ks)
    for _, k in ipairs(ks) do parts[#parts + 1] = k .. "=" .. M.trace_text(v[k]) end
    return ("{%s}"):format(table.concat(parts, ",")):sub(1, MAX_TRACE_TEXT)
  end
  -- The same validity check every read makes first; an object that is not valid is not named.
  local vok, valid = pcall(function() return v:IsValid() end)
  if not vok or valid ~= true then return "object (not valid)" end
  local cok, cls = pcall(function() return v:GetClass():GetFName():ToString() end)
  local nok, nm = pcall(function() return v:GetFName():ToString() end)
  if cok and nok and type(cls) == "string" and type(nm) == "string" then return cls .. " " .. nm end
  return "object"
end

-- env: ue (the UE4SS globals), log, clock, bc (breadcrumb, optional), trigger_feel (read the fire
-- mode's timing for the triggerfeel line), signal (a trace.lua trace, optional: every read result,
-- by step id and member, when it changes)
function M.new(env)
  local ue, log, bc = env.ue or {}, env.log, env.bc
  local signal = env.signal
  local trigger_feel = env.trigger_feel == true
  local follow_rechamber = reads(env.rechamber)
  local beam_continuous = env.beam_continuous == true
  local follow_poison, follow_medkit = reads(env.lightbar_poison), reads(env.lightbar_medkit)
  local poison, medkit = signals.new_poison(), signals.new_medkit()
  local clock = env.clock or os.clock
  local self = {}
  local trace = nil

  local function describe_result(v)
    if v == nil then return "nil" end
    local t = type(v)
    if t ~= "userdata" and t ~= "table" then return tostring(v) end
    local ok, s = pcall(function() return v:GetFullName() end)
    if ok and type(s) == "string" then return s end
    local ok2, s2 = pcall(tostring, v)
    return ok2 and s2 or t
  end

  -- One breadcrumb, then the access. Returns what fn returned (up to two values); nil when denied or failed.
  local function acc(id, detail, fn)
    if bc and not bc:enter(id, detail) then
      if trace then trace[#trace + 1] = { id = id, detail = detail, result = "DENIED (previous crash)" } end
      if signal and signal.on then pcall(signal.value, signal, id, detail, "DENIED") end
      return nil
    end
    local ok, a, b = pcall(fn)
    if not ok then
      log.once("warn", id .. ": " .. tostring(a))
      a, b = nil, nil
    end
    if trace then trace[#trace + 1] = { id = id, detail = detail, result = describe_result(a) .. (b ~= nil and (" (" .. tostring(b) .. ")") or "") } end
    if signal and signal.on then
      -- The trace must never cost a read its result.
      pcall(function()
        local tok, txt = pcall(M.trace_text, a, b)
        signal:value(id, detail, tok and txt or "?")
      end)
    end
    return a, b
  end

  local function raw_valid(o)
    if o == nil then return false end
    local ok, v = pcall(function() return o:IsValid() end)
    return ok and v == true
  end

  -- RemoteUnrealParam values need :get(); plain values pass through.
  local function unwrap(v)
    local t = type(v)
    if t == "userdata" or t == "table" then
      local ok, got = pcall(function() return v:get() end)
      if ok and got ~= nil then return got end
    end
    return v
  end

  local function text(v)
    if v == nil then return nil end
    local t = type(v)
    if t == "string" then return v end
    if t == "userdata" or t == "table" then
      local ok, s = pcall(function() return v:ToString() end)
      if ok and type(s) == "string" then return s end
    end
    local ok, s = pcall(tostring, v)
    return ok and s or nil
  end

  -- Reflected members of an object's class and supers: { props = {name = type word}, fns = {name = true} },
  -- cached per class. nil when the class cannot be reflected.
  local class_cache = {}
  local function reflect(o)
    local ok, cls = pcall(function() return o:GetClass() end)
    if not ok or cls == nil then return nil end
    local kok, key = pcall(function() return cls:GetFullName() end)
    if not kok or type(key) ~= "string" then return nil end
    local hit = class_cache[key]
    if hit ~= nil then return hit or nil end
    local props, fns, n = {}, {}, 0  -- n counts members found
    local c, guard = cls, 0
    while c ~= nil and guard < 32 do
      guard = guard + 1
      pcall(function()
        c:ForEachProperty(function(p)
          local nm = text(p:GetFName():ToString())
          local full = text(p:GetFullName())
          if nm and props[nm] == nil then props[nm] = (full and full:match("^(%S+)")) or "?"; n = n + 1 end
        end)
      end)
      pcall(function()
        c:ForEachFunction(function(f)
          local nm = text(f:GetFName():ToString())
          if nm then fns[nm] = true; n = n + 1 end
        end)
      end)
      local sok, sup = pcall(function() return c:GetSuperStruct() end)
      if not sok or sup == nil or not raw_valid(sup) then break end
      c = sup
    end
    local r = (n > 0) and { props = props, fns = fns } or false
    class_cache[key] = r
    return r or nil
  end

  -- Lookups ------------------------------------------------------------------------------

  function self.find_first(id, class)
    if type(ue.FindFirstOf) ~= "function" then return nil end
    return (acc(id, class, function()
      local o = ue.FindFirstOf(class)
      if o ~= nil and raw_valid(o) then return o end
    end))
  end

  function self.find_all(id, class)
    if type(ue.FindAllOf) ~= "function" then return {} end
    return acc(id, class, function()
      local t = ue.FindAllOf(class)
      local out = {}
      if type(t) == "table" then for _, o in ipairs(t) do if raw_valid(o) then out[#out + 1] = o end end end
      return out
    end) or {}
  end

  function self.static_find(id, path)
    if type(ue.StaticFindObject) ~= "function" then return nil end
    return (acc(id, path, function()
      local o = ue.StaticFindObject(path)
      if o ~= nil and raw_valid(o) then return o end
    end))
  end

  -- Property read. Returns value, status: "ok"; "invalid" (the object is not valid); "unreflected"
  -- (class cannot be reflected, so nothing is read); "absent" (not a member of the class, or the
  -- placeholder); "null" (a member, but nil or an invalid object).
  function self.read(id, o, name, keep_invalid)
    if o == nil then return nil, "invalid" end
    local v, status = acc(id, name, function()
      if not raw_valid(o) then return nil, "invalid" end
      local r = reflect(o)
      if r == nil then return nil, "unreflected" end
      if r.props[name] == nil then return nil, "absent" end
      local val = unwrap(o[name])
      if val == nil then return nil, "null" end
      if not M.is_real(val, keep_invalid) then
        local ok, s = pcall(tostring, val)
        return nil, (ok and type(s) == "string" and s:find("^TrivialObject")) and "absent" or "null"
      end
      return val, "ok"
    end)
    return v, status or "absent"
  end

  -- Type word of a reflected property ("ObjectProperty", ...), or nil.
  function self.prop_type(id, o, name)
    return (acc(id, name, function()
      if not raw_valid(o) then return nil end
      local r = reflect(o)
      return r and r.props[name] or nil
    end))
  end

  -- A zero-parameter getter from the allowlist, on a valid object whose class declares it.
  function self.call0(id, o, fname)
    if o == nil or not names.callable[fname] then return nil end
    return (acc(id, fname, function()
      if not raw_valid(o) then return nil end
      local r = reflect(o)
      if r == nil or not r.fns[fname] then return nil end
      local v = unwrap(o[fname](o))
      if M.is_real(v, true) then return v end
    end))
  end

  function self.full_name(id, o)
    if o == nil then return nil end
    return (acc(id, "GetFullName", function()
      if not raw_valid(o) then return nil end
      return text(o:GetFullName())
    end))
  end

  -- Class names from the object's class up to its root.
  function self.class_chain(id, o)
    return acc(id, "class chain", function()
      local chain = {}
      if not raw_valid(o) then return chain end
      local c, guard = o:GetClass(), 0
      while c ~= nil and guard < 24 do
        guard = guard + 1
        chain[#chain + 1] = text(c:GetFName():ToString()) or "?"
        local sup = c:GetSuperStruct()
        if sup == nil or not raw_valid(sup) then break end
        c = sup
      end
      return chain
    end) or {}
  end

  -- Fields of a plain struct (no UObject behind it, so no reflection to check against: the field
  -- names come from the headers). Returns a table of the fields that read as real values.
  local function struct_fields(s, fields)
    local out = {}
    for _, f in ipairs(fields) do
      local ok, v = pcall(function() return s[f] end)
      if ok then
        v = unwrap(v)
        if M.is_real(v, true) and (type(v) ~= "userdata" and type(v) ~= "table") then out[f] = v end
      end
    end
    return out
  end

  local function read_profile(s)
    if s == nil then return nil end
    local p = struct_fields(s, names.struct_fields.profile)
    -- MultiPosFBStrengths and MultiPosVibeAmplitudes are fixed arrays of ten; how UE4SS exposes a
    -- fixed-size array property is unknown, so they are not read here (the local data file has them).
    return p
  end

  local function read_colour(s)
    if s == nil then return nil end
    return struct_fields(s, { "R", "G", "B", "A" })
  end

  local function read_loc(s)
    if s == nil then return nil end
    local l = struct_fields(s, { "StringTableID", "StringID" })
    local ok, n = pcall(function() return text(unwrap(s.StringTableName)) end)
    if ok then l.StringTableName = n end
    return l
  end

  -- Iterates a TMap into a list of { key, value } pairs, converting both inside the callback.
  local function map_pairs(map, convert_key, convert_value)
    local out = {}
    if map == nil then return out end
    pcall(function()
      map:ForEach(function(k, v)
        if #out >= MAX_MAP_ENTRIES then log.once("warn", "data: a map has more than " .. MAX_MAP_ENTRIES .. " entries; the rest are not read"); return true end
        out[#out + 1] = { key = convert_key(unwrap(k)), value = convert_value(unwrap(v)) }
      end)
    end)
    return out
  end

  -- Data assets ----------------------------------------------------------------------------

  local data = { triggers = nil, lightbar = nil }
  local attempts, last_try = {}, {}

  local function soft_path(v)
    if v == nil then return nil end
    local tries = {
      function() return v:ToString() end,
      function() return v:GetPathName() end,
      function() return type(v) == "string" and v or nil end,
      function() return v:get():GetFullName() end,
      function() return tostring(v) end,
    }
    for i, t in ipairs(tries) do
      local ok, s = pcall(t)
      local p = ok and datatables.asset_path(s) or nil
      if p then return p, i end
    end
    return nil
  end

  local function loaded_asset(id, class)
    for _, o in ipairs(self.find_all(id, class)) do
      local fn = self.full_name(id .. ".name", o)
      if fn and not fn:find("Default__", 1, true) then return o end
    end
    return nil
  end

  local function ensure_asset(label, settings_path, settings_prop, class, convert, fallback_path)
    local path_found = false
    local asset = loaded_asset("data." .. label .. ".find", class)
    if not asset then
      local settings = self.static_find("data." .. label .. ".settings", settings_path)
      -- A soft reference to an unloaded asset reports itself invalid, so it is read without that check.
      local ref = settings and self.read("data." .. label .. ".softpath", settings, settings_prop, true)
      local path, how = nil, nil
      if ref ~= nil then
        path, how = acc("data." .. label .. ".softpath.parse", settings_prop, function() return soft_path(ref) end)
      end
      log.once("info", ("data: %s asset path from %s.%s = %s (read via attempt %s)"):format(label, settings_path, settings_prop, tostring(path), tostring(how)))
      if not path and fallback_path then
        path = fallback_path
        log.once("info", ("data: %s settings pointer is empty; using the known asset path %s"):format(label, fallback_path))
      end
      path_found = path ~= nil
      if path and type(ue.LoadAsset) == "function" then
        acc("data." .. label .. ".load", path, function() ue.LoadAsset(path) end)
        asset = loaded_asset("data." .. label .. ".find", class)
        -- What the load did, whichever way it went: how many objects of the class FindAllOf sees, and
        -- whether the exact path now resolves.
        local seen = #self.find_all("data." .. label .. ".postcheck.all", class)
        local by_path = self.static_find("data." .. label .. ".postcheck.path", path)
        log.once("info", ("data: after LoadAsset(%s): FindAllOf(%s) sees %d object(s); StaticFindObject(path) %s"):format(path, class, seen, by_path and "found it" or "returned nothing"))
        if not asset and by_path then
          -- The path resolves though the class search found nothing; use the object the path gave.
          asset = by_path
          log.once("info", "data: using the object StaticFindObject returned for " .. path)
        end
      end
    end
    if not asset then return nil, path_found end
    -- Converted at once into plain tables; the object is not touched again.
    return acc("data." .. label .. ".convert", class, function() return convert(asset) end), true
  end

  local function convert_triggers(asset)
    local r = reflect(asset)
    local function map(name) return (r and r.props[name]) and unwrap(asset[name]) or nil end
    local function weapon_profiles(v)
      if v == nil then return nil end
      local ok1, main = pcall(function() return v.MainFireProfile end)
      local ok2, alt = pcall(function() return v.AlternativeFireProfile end)
      return { MainFireProfile = ok1 and read_profile(unwrap(main)) or nil, AlternativeFireProfile = ok2 and read_profile(unwrap(alt)) or nil }
    end
    return datatables.triggers{
      common = map_pairs(map("CommonWeaponTriggerProfiles"), function(k) return k end, weapon_profiles),
      custom = map_pairs(map("CustomWeaponTriggerProfiles"), read_loc, weapon_profiles),
    }
  end

  local function convert_lightbar(asset)
    local r = reflect(asset)
    local function member(name) return (r and r.props[name]) and unwrap(asset[name]) or nil end
    local function state(v)
      if v == nil then return nil end
      local s = struct_fields(v, names.struct_fields.lightbar_state)
      for _, c in ipairs(names.struct_fields.lightbar_state_colours) do
        local ok, col = pcall(function() return v[c] end)
        if ok then s[c] = read_colour(unwrap(col)) end
      end
      return s
    end
    return datatables.lightbar{
      default = read_colour(member("DefaultColour")),
      states = map_pairs(member("LightBarStates"), function(k) return k end, state),
      damage = map_pairs(member("DamageLightBarData"), function(k) return k end, read_colour),
    }
  end

  -- Loads each asset once (retried every 30 s, ten times at most). Returns the data, which holds
  -- only plain tables. `fresh` lists what was loaded by this call.
  function self.load_data()
    local fresh = {}
    local now = clock()
    local jobs = {
      { "triggers", names.paths.trigger_settings, "AdaptiveTriggerData", names.classes.trigger_asset, convert_triggers, names.paths.trigger_asset },
      { "lightbar", names.paths.lightbar_settings, "LightBarDataAsset", names.classes.lightbar_asset, convert_lightbar, names.paths.lightbar_asset },
    }
    for _, j in ipairs(jobs) do
      local label = j[1]
      if not data[label] then
        if (attempts[label] or 0) >= MAX_LOAD_ATTEMPTS then
          log.once("warn", "data: giving up on the " .. label .. " asset after " .. MAX_LOAD_ATTEMPTS .. " attempts")
        elseif not last_try[label] or now - last_try[label] >= LOAD_RETRY_SECONDS then
          last_try[label] = now
          local d, counted = ensure_asset(label, j[2], j[3], j[4], j[5], j[6])
          -- Only an attempt that found a path to load counts toward giving up, so waiting in a menu does not use them up.
          if counted then attempts[label] = (attempts[label] or 0) + 1 end
          if d then data[label] = d; fresh[#fresh + 1] = label end
        end
      end
    end
    return data, fresh
  end

  function self.data() return data end

  -- Data from the local file: plain tables, no game access at all. Returns the labels set.
  -- The per-weapon feel table (feel.lua, ow2ds_feel.lua): { ["table:string"] = entry }.
  local feel_weapons = nil
  function self.inject_feel(weapons)
    feel_weapons = type(weapons) == "table" and weapons or nil
  end

  function self.inject_data(d)
    local set = {}
    for _, label in ipairs{ "triggers", "lightbar" } do
      if d[label] and not data[label] then data[label] = d[label]; set[#set + 1] = label end
    end
    return set
  end

  -- Polling groups. Each returns a partial snapshot and ends with the crumb cleared. -----------------

  -- The player controller, found once per poll by the caller. Its full name identifies it, so the
  -- caller can tell when it changed (a level load); the identity is the only thing read before the
  -- world has settled. Everything else is reached from this object downward within the same poll.
  function self.controller()
    local pc = self.find_first("player.pc", names.classes.controller)
    if not pc then return nil end
    local id = self.full_name("player.pcname", pc)
    if not id then return nil end
    return pc, id
  end

  -- The same access has the same step id in every group, so one crash denies it everywhere.
  local function player(pc)
    if not pc then return nil end
    return pc, (self.read("player.pawn", pc, "Pawn"))
  end

  local function weapon_of(prefix, pawn)
    local eq = self.read("player.equip", pawn, "EquipmentComponent")
    if not eq then return nil, nil end
    return (self.read("player.weapon", eq, "EquippedWeapon")), eq
  end

  -- Pause, reload, holster and death: the reasons the game's own subsystem releases the triggers for.
  -- (Pause is not read: the only reflected route was WorldSettings.PauserPlayerState on objects found
  -- by FindAllOf, which crashed a level load in run 7.)
  function self.group_release(pc)
    local snap = {}
    local _, pawn = player(pc)
    if pawn then
      local weapon = weapon_of("release", pawn)
      if weapon then
        local r = self.call0("release.reloading", weapon, "IsReloading")
        if type(r) == "boolean" then snap.reloading = r end
        local h = self.call0("release.holstered", weapon, "IsHolstered")
        if type(h) == "boolean" then snap.holstered = h end
        local e = self.call0("release.empty", weapon, "IsEmptyAndNeedsReload")
        if type(e) == "boolean" then snap.empty = e end
      else
        snap.reloading, snap.holstered, snap.empty = false, false, false
      end
      local health = self.read("release.health", pawn, "HealthComponent")
      if health then
        local s = self.call0("release.state", health, "GetStateOfBeing")
        if s ~= nil then snap.dead = modes.is_dead(s) end
      end
    else
      snap.reloading, snap.holstered, snap.dead, snap.empty = false, false, false, false
    end
    return snap
  end

  -- A menu, conversation or cutscene, from the player's animation instances (docs/lua-mod.md, "Pause
  -- and conversations"). Every object is reached from the pawn within this poll; each read has its own
  -- step so a crash disables only itself. A value that cannot be read is left out, so the last one stands.
  -- opts.cinematic: also read the third-person instance's cinematic flag.
  local CONVERSATION_FLAGS = M.CONVERSATION_FLAGS
  -- A pause that cannot be read for UNKNOWN_LIMIT polls in a row while the player is there is let go,
  -- so a cutscene that ends while its flag is unreadable cannot hold the triggers off for good.
  local UNKNOWN_LIMIT = 3
  local pause_unknown = 0
  local pause_reason = nil
  function self.group_pause(pc, opts)
    local snap = {}
    if not pc then return snap end
    local _, pawn = player(pc)
    if not pawn then snap.paused = false; return snap end
    local values = {}
    local fpv = self.read("pause.fpvmesh", pawn, "FPVMesh")
    local anim = fpv and self.read("pause.fpvanim", fpv, "AnimScriptInstance")
    if anim then
      for _, f in ipairs(CONVERSATION_FLAGS) do values[f[2]] = (self.read(f[1], anim, f[2])) end
    end
    local cinematic = opts and opts.cinematic
    if cinematic then
      local mesh = self.read("pause.mesh", pawn, "Mesh")
      local tpv = mesh and self.read("pause.tpvanim", mesh, "AnimScriptInstance")
      local c = M.CINEMATIC_FLAG
      if tpv then values[c[2]] = (self.read(c[1], tpv, c[2])) end
    end
    local known, any, why, unused = M.pause_decision(values, cinematic)
    if known then
      pause_unknown = 0
      snap.paused = any
      -- Which flag holds the pause is the only way to tell a real conversation from a flag that is
      -- always set on PC, so every change is logged by name.
      local reason = table.concat(why, "+")
      local aside = #unused > 0 and (" (" .. table.concat(unused, "+") .. " is set, not used)") or ""
      if reason .. aside ~= pause_reason then
        pause_reason = reason .. aside
        log.info((reason == "" and "pause: none of the flags is set" or ("pause: held by " .. reason)) .. aside)
      end
    else
      pause_unknown = pause_unknown + 1
      if pause_unknown >= UNKNOWN_LIMIT then snap.paused = false end
    end
    return snap
  end

  local waiting_logged = false
  local last_feel = { id = nil, values = {} }

  -- The equipped weapon and the trigger profiles that go with it.
  -- The weapon group decides whether the equipped weapon is worth following through its rechamber;
  -- the fast group (group_rechamber) then polls it every tick. Both are false until proven otherwise.
  local rechamber_watch = false
  function self.watching_rechamber() return rechamber_watch end
  -- A new level: nothing is followed until the weapon group has read the weapon again.
  function self.level_changed()
    rechamber_watch = false
    poison:reset(); medkit:reset()
  end

  function self.group_weapon(pc)
    local snap = { weapon_known = true }
    -- A state left over from another weapon must not hold the new one: cleared unless this poll finds
    -- a weapon that is followed, whose fast group then owns the value.
    rechamber_watch = false
    if follow_rechamber then snap.rechambering = false end
    local _, pawn = player(pc)
    if not pawn then return snap end
    local weapon = weapon_of("weapon", pawn)
    if not weapon then return snap end
    local id = self.full_name("weapon.id", weapon)
    local name_struct = self.read("weapon.name", weapon, "Name", true)
    local loc = name_struct and acc("weapon.name.fields", "FLocString", function() return read_loc(name_struct) end) or nil
    local mode = self.read("weapon.mode", weapon, "PrimaryMode")
    local chain = mode and self.class_chain("weapon.modeclass", mode) or {}
    local melee, ranged = false, false
    for _, c in ipairs(chain) do
      if c:find(names.chain.melee_mode, 1, true) then melee = true end
      if c:find(names.chain.fire_mode, 1, true) then ranged = true end
    end
    local fire_mode = (ranged and not melee) and self.read("weapon.firemode", mode, "FireMode") or nil
    local mode_name = modes.trigger_mode_for(fire_mode, melee)
    local sel = datatables.select(data.triggers, mode_name, loc)
    local why = sel and sel.source or ("no profiles: " .. datatables.explain(data.triggers, mode_name, loc))
    if not data.triggers and not waiting_logged then
      waiting_logged = true
      log.info("triggers: waiting on data; the trigger data asset is not loaded yet, so nothing is sent")
    end
    log.once("info", ("weapon %s: fire mode %s, trigger mode %s, name key %s -> %s"):format(
      tostring(id), tostring(fire_mode), tostring(mode_name), tostring(datatables.loc_key(loc)), why))
    snap.weapon = { id = id or "?", fire = sel and sel.fire, aim = sel and sel.aim, disabled = sel and sel.disabled, melee = melee }
    if follow_rechamber and fire_mode ~= nil then
      -- The same fire mode object, same poll, through the same reflection-checked read; a member that cannot be read leaves the weapon alone.
      local info = {
        requires = self.read("weapon.rechamber.req", mode, "bRequiresReChamberOnFire"),
        time = self.read("weapon.rechamber.time", mode, "ReChamberTime"),
        ads_alt = self.read("weapon.rechamber.altads", mode, "bUseAlternateADSRechamberTime"),
        ads_time = self.read("weapon.rechamber.adstime", mode, "ADSRechamberTime"),
      }
      if rechamber.engage(info) then
        rechamber_watch = true
        snap.rechambering = nil
        log.once("info", ("weapon %s: rechambers for %.2f s; following it every poll"):format(tostring(id), info.time))
      end
    end
    if trigger_feel then
      -- The same fire mode object, same poll, through the same reflection-checked read; only when
      -- it is a ranged mode whose FireMode read succeeded.
      local fm = nil
      if fire_mode ~= nil then
        fm = {}
        -- A member whose read fails keeps the value last read for this same weapon, so one bad
        -- poll cannot change the line (and drop the kicks of a pull in progress).
        -- Only a weapon known by name and fire mode may lend itself its last values.
        local who = id and (tostring(id) .. "#" .. tostring(fire_mode)) or nil
        if who == nil or last_feel.id ~= who then last_feel = { id = who, values = {} } end
        for _, m in ipairs(names.feel_members) do
          local v = self.read("weapon.feel." .. m, mode, m)
          if type(v) == "number" then last_feel.values[m] = v else v = last_feel.values[m] end
          fm[m] = v
        end
      end
      local key = datatables.loc_key(loc)
      local entry = feel_weapons and key and feel_weapons[key] or nil
      local game_profile = sel and type(sel.source) == "string" and sel.source:find("^custom") ~= nil
      snap.weapon.feel = feel.apply(feel.describe(mode_name, fm), entry, game_profile)
      if beam_continuous then snap.weapon.feel = feel.beam(snap.weapon.feel, id) end
      log.once("info", ("weapon %s: trigger feel %s"):format(tostring(id), tostring(feel.line("right", snap.weapon.feel))))
    end
    return snap
  end

  -- Melee blocking (flag block_feel, off by default). Whether the equipped weapon is melee comes from the
  -- weapon group; the state machine applies the resistance only then.
  function self.group_block(pc)
    local snap = {}
    local _, pawn = player(pc)
    -- No player or no component: not blocking, so a block cannot outlive a death or a respawn.
    if not pawn then snap.blocking = false; return snap end
    local comp = self.read("block.comp", pawn, "BlockComponent")
    if not comp then snap.blocking = false; return snap end
    local b = self.read("block.flag", comp, "bBlocking")
    if type(b) == "boolean" then snap.blocking = b end
    return snap
  end

  -- Whether a followed weapon is cycling its action. Run every tick while the weapon group has found
  -- such a weapon (a cycle is shorter than the slow rotation); the same pawn, equipment and weapon steps.
  function self.group_rechamber(pc)
    local snap = {}
    if not rechamber_watch then return snap end
    local _, pawn = player(pc)
    local weapon = pawn and weapon_of("rechamber", pawn) or nil
    if not weapon then snap.rechambering = false; return snap end
    local r = self.call0("rechamber.state", weapon, "IsRechambering")
    if type(r) == "boolean" then snap.rechambering = r end
    return snap
  end

  -- A light bar state from the game's data, with its cycle held to the flash-rate limit (design guide L8).
  local function rate_limited(name, state)
    local out, stretched = lightbar.limit_rate(state)
    if stretched then log.once("info", ("light bar: %s cycles every %s s in the game's data; shown every %s s (design guide L8)"):format(name, tostring(state.ColorCycleDuration), tostring(out.ColorCycleDuration))) end
    return out
  end

  -- Light bar states that can be read as state: time dilation and gadgets, and, behind their own flags,
  -- radiation exposure (shown as ZyraniumPoisoning) and a dose from the med kit (shown as MedKit). Proximity
  -- and damage exist only as delegates, so they are not read (docs/lua-mod.md).
  function self.group_lightbar(pc)
    local snap = { bars = {} }
    local states = data.lightbar and data.lightbar.states or {}
    local _, pawn = player(pc)
    if not pawn then return snap end
    local ttd = self.read("lightbar.ttd", pawn, "TacticalTimeDilationComponent")
    if ttd and self.call0("lightbar.ttd.active", ttd, "IsTTDActive") == true and states.TacticleTimeDilation then
      snap.bars.TacticleTimeDilation = states.TacticleTimeDilation
    end
    local eq = self.read("player.equip", pawn, "EquipmentComponent")
    if eq then
      if self.call0("lightbar.nray", eq, "IsUsingNRayScanner") == true and states.NRayScanner then snap.bars.NRayScanner = states.NRayScanner end
      if self.call0("lightbar.gadget", eq, "IsGadgetActivated") == true and not snap.bars.NRayScanner and states.ShieldProjector then
        local gadget = self.read("lightbar.equippedgadget", eq, "EquippedGadget")
        local chain = gadget and self.class_chain("lightbar.gadgetclass", gadget) or {}
        for _, c in ipairs(chain) do
          if c:find(names.chain.shield_gadget, 1, true) then snap.bars.ShieldProjector = states.ShieldProjector; break end
        end
      end
    end
    if follow_poison then
      local health = self.read("lightbar.health", pawn, "HealthComponent")
      local rad = health and self.call0("lightbar.rad", health, "GetNormalizedRadToxicity")
      if poison:observe(rad) and states.ZyraniumPoisoning then snap.bars.ZyraniumPoisoning = rate_limited("ZyraniumPoisoning", states.ZyraniumPoisoning) end
    end
    if follow_medkit then
      local kit = self.read("lightbar.medkitcomp", pawn, "MedKitComponent")
      local tox = kit and self.call0("lightbar.toxicity", kit, "GetCurrentToxicity")
      if medkit:observe(clock(), tox) and states.MedKit then snap.bars.MedKit = rate_limited("MedKit", states.MedKit) end
    end
    return snap
  end

  -- The game's own controller toggles (game_settings.lua decides what to send). The settings object
  -- belongs to the engine, not a level, but it is still read only once the world has settled. Its
  -- class default object is skipped: it holds the defaults, not the player's values. Plain bool
  -- properties are read; the getters are not called.
  local GAME_TOGGLES = {
    { field = "rumble", prop = "bControllerRumbleEnabled" },
    { field = "triggers", prop = "bControllerAdaptiveTriggersEnabled" },
    { field = "lightbar", prop = "bControllerLightBarEnabled" },
  }
  function self.group_game_settings()
    local o
    for _, c in ipairs(self.find_all("gamesettings.find", names.classes.game_user_settings)) do
      local fn = self.full_name("gamesettings.name", c)
      if fn and not fn:find("Default__", 1, true) then o = c; break end
    end
    if not o then return nil end
    local out = {}
    for _, t in ipairs(GAME_TOGGLES) do
      local v = self.read("gamesettings." .. t.field, o, t.prop)
      if type(v) == "boolean" then out[t.field] = v end
    end
    return out
  end

  -- Our own rows in the game's Options menu (menu_rows.lua): their values as the settings subsystem
  -- holds them, by tag. Reads the two value maps of the live subsystem (OEISettings.hpp
  -- UOEISettingsSubsystem: RuntimeBoolSettings, RuntimeFloatSettings), never calls its getters and
  -- writes nothing. A map's keys are FGameplayTag (TagName) and its values FOEIRuntimeBoolSetting
  -- (bValue) or FOEIRuntimeFloatSetting (Value), plain structs with header field names only.
  -- A map is walked the way T38 bounds the probe's arrays: its size is read first, a map whose size
  -- is unknown or implausible is not walked, at most MENU_MAP_CAP entries are taken, and ForEach is
  -- stopped by raising as well as by returning true, since UE4SS does not document that return
  -- true stops it. A cap bounds the number of calls into UE4SS, not the length of one native call.
  local MENU_MAP_CAP, MENU_MAP_PLAUSIBLE = 256, 100000
  local STOP_MAP = {}
  local function bounded_map(map, cap, fn)
    local ok, n = pcall(function() return map:Num() end)
    n = ok and tonumber(n) or nil
    if n == nil or n < 0 or n ~= math.floor(n) or n > MENU_MAP_PLAUSIBLE then
      log.once("warn", "menu rows: a value map's size is unknown or implausible (" .. tostring(n) .. "); not walked")
      return
    end
    local take, done = math.min(n, cap), 0
    pcall(function()
      map:ForEach(function(k, v)
        if done >= take then error(STOP_MAP) end
        done = done + 1
        fn(k, v)
        if done >= take then return true end
      end)
    end)
  end
  local MENU_MAPS = {
    { id = "menurows.bools", prop = "RuntimeBoolSettings", field = "bValue" },
    { id = "menurows.floats", prop = "RuntimeFloatSettings", field = "Value" },
  }
  -- all: also collect the game's own tags, so a later capture can show the maps read at all.
  function self.group_menu_rows(all)
    local o
    for _, cname in ipairs(names.classes.settings_subsystem) do
      for _, c in ipairs(self.find_all("menurows.find", cname)) do
        local fn = self.full_name("menurows.name", c)
        if fn and not fn:find("Default__", 1, true) then o = c; break end
      end
      if o then break end
    end
    if not o then return nil end
    local out = {}
    for _, m in ipairs(MENU_MAPS) do
      local map = self.read(m.id, o, m.prop)
      if map ~= nil then
        -- The walk itself is one breadcrumbed step: a crash inside ForEach denies this map next time.
        acc(m.id, "walk", function()
          bounded_map(map, MENU_MAP_CAP, function(k, v)
            local kok, key = pcall(function() return text(unwrap(unwrap(k).TagName)) end)
            local vok, val = pcall(function() return unwrap(unwrap(v)[m.field]) end)
            if kok and key and (all or menu_rows.by_tag[key]) and vok and (type(val) == "boolean" or type(val) == "number") then
              out[key] = val
            end
          end)
        end)
      end
    end
    return out
  end

  -- The one write ----------------------------------------------------------------------------

  -- The only write path in the mod. It is narrow on purpose: one property name, only on a valid,
  -- non-default object whose reflected class declares that property as an ObjectProperty, only with a
  -- valid object value. Both of the mod's writes (the icon swap and its restore) come through here.
  local WRITABLE = { XboxControllerData = true }
  function self.set(o, name, value)
    if not WRITABLE[name] then return false, "refusing to write " .. tostring(name) .. ": not an allowed property" end
    if value == nil or type(value) ~= "userdata" and type(value) ~= "table" then return false, "value is not an object" end
    local result, why = acc("glyphs.write", name, function()
      if not raw_valid(o) then return false, "object is not valid" end
      local full = text(o:GetFullName()) or ""
      if full:find("Default__", 1, true) then return false, "refusing to write a default object" end
      local r = reflect(o)
      if r == nil then return false, "the class's properties cannot be reflected" end
      if r.props[name] == nil then return false, name .. " is not in the class's reflected property list" end
      if r.props[name] ~= "ObjectProperty" then return false, name .. " is " .. tostring(r.props[name]) .. ", not ObjectProperty" end
      if not M.is_real(value) or not raw_valid(value) then return false, "value is not a valid object" end
      o[name] = value
      return true, unwrap(o[name])
    end)
    -- acc returns the function's two results as (result, why): for a success the second is the read-back.
    if result == true then return true, why end
    return false, why or "write step was skipped or failed"
  end

  -- The one call that changes the game's state, for the dev_give command (give.lua). Narrow like set():
  -- one library function from names.give, called on that library's default object, with a class object
  -- the caller's allowlist named and a count of 1-99. Every lookup is its own breadcrumb step; the call
  -- is "give.call". Returns true, or false and a reason.
  local MAX_GIVE_COUNT = 99
  function self.give(path, count)
    if type(path) ~= "string" or not path:find("^/Game/[%w_/]+%.[%w_]+_C$") then return false, "not a class path" end
    if type(count) ~= "number" or count ~= math.floor(count) or count < 1 or count > MAX_GIVE_COUNT then return false, "count must be a whole number from 1 to " .. MAX_GIVE_COUNT end
    local lib = self.static_find("give.cdo", names.paths.scripts_library)
    if lib == nil or not M.is_real(lib) then return false, "the item library object was not found" end
    local cls = self.static_find("give.class", path)
    if cls == nil and type(ue.LoadAsset) == "function" then
      acc("give.load", path, function() ue.LoadAsset(path) end)
      cls = self.static_find("give.class", path)
    end
    if cls == nil then return false, "class not loaded" end
    local result, why = acc("give.call", path, function()
      if not raw_valid(lib) or not raw_valid(cls) or not M.is_real(cls) then return false, "object is not valid" end
      local full = text(lib:GetFullName()) or ""
      if not full:find("Default__" .. names.give.library, 1, true) then return false, "not the library's default object" end
      local r = reflect(lib)
      if r == nil or not r.fns[names.give.fn] then return false, names.give.fn .. " is not in the library's reflected function list" end
      lib[names.give.fn](lib, cls, count)
      return true
    end)
    if result == true then return true end
    return false, why or "give step was skipped or failed"
  end

  -- Probe support ---------------------------------------------------------------------------

  function self.set_trace(t) trace = t end

  self.text, self.unwrap, self.acc = text, unwrap, acc
  return self
end

return M
