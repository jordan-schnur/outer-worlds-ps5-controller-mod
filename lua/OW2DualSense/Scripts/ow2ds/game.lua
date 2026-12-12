-- UE4SS-facing reader: turns whatever the game exposes into a plain snapshot for the
-- poller. Every engine call goes through pcall, failures are logged once per message,
-- and nothing here may raise. Not unit-tested against a real game; see docs/lua-mod.md.
local names = require("ow2ds.names")

local M = {}

-- Run 1 showed that reading a property a class does not have returns a non-nil
-- placeholder that prints as "TrivialObject: <address>", so a nil check is not enough.
-- A value is real unless it is nil, that placeholder, or an object that says it is invalid.
-- keep_invalid: accept an object that reports itself invalid, as an unloaded soft or asset
-- reference may; the placeholder is still rejected.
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

function M.new(env)
  local ue = env.ue or {}
  local log = env.log
  local clock = env.clock or os.clock
  local self = {}

  local function safe(label, fn, ...)
    local ok, a = pcall(fn, ...)
    if not ok then log.once("warn", label .. ": " .. tostring(a)); return nil end
    return a
  end

  local function valid(o)
    if o == nil then return false end
    return safe("IsValid", function() return o:IsValid() end) == true
  end

  local function find_first(class)
    if type(ue.FindFirstOf) ~= "function" then return nil end
    local o = safe("FindFirstOf " .. class, ue.FindFirstOf, class)
    if valid(o) then return o end
    return nil
  end

  local function find_all(class)
    if type(ue.FindAllOf) ~= "function" then return {} end
    local t = safe("FindAllOf " .. class, ue.FindAllOf, class)
    return type(t) == "table" and t or {}
  end

  local function static_find(path)
    if type(ue.StaticFindObject) ~= "function" then return nil end
    local o = safe("StaticFindObject " .. path, ue.StaticFindObject, path)
    if valid(o) then return o end
    return nil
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

  -- Property names of an object's class and its supers, cached per class. Returns nil
  -- when the class cannot be reflected, in which case only the placeholder check applies.
  local class_props = {}
  local function props_of(o)
    local cls = safe("GetClass", function() return o:GetClass() end)
    if cls == nil then return nil end
    local key = text(safe("GetFullName", function() return cls:GetFullName() end))
    if not key then return nil end
    local cached = class_props[key]
    if cached ~= nil then return cached or nil end
    local set, n = {}, 0
    local c, guard = cls, 0
    while c ~= nil and guard < 32 do
      guard = guard + 1
      local ok = pcall(function()
        c:ForEachProperty(function(p)
          local nm = text(safe("property name", function() return p:GetFName():ToString() end))
          -- The value is the property's type word ("ObjectProperty", ...), read from its full name.
          local full = text(safe("property full name", function() return p:GetFullName() end))
          if nm and set[nm] == nil then set[nm] = (full and full:match("^(%S+)")) or "?"; n = n + 1 end
        end)
      end)
      if not ok then break end
      local sup = safe("GetSuperStruct", function() return c:GetSuperStruct() end)
      if sup == nil or not valid(sup) then break end
      c = sup
    end
    class_props[key] = n > 0 and set or false
    return n > 0 and set or nil
  end

  local function has_prop(o, name)
    local set = props_of(o)
    if set == nil then return true end  -- unknown class layout: let the value check decide
    return set[name] ~= nil
  end

  -- Type word of a reflected property ("ObjectProperty", "SoftObjectProperty", ...), or nil.
  local function prop_type(o, name)
    local set = props_of(o)
    return set and set[name] or nil
  end

  -- The one way every property is read: absent for a missing property, a placeholder or an invalid object.
  local function prop(o, name, keep_invalid)
    if o == nil or not has_prop(o, name) then return nil end
    local v = unwrap(safe("read " .. name, function() return o[name] end))
    if M.is_real(v, keep_invalid) then return v end
    return nil
  end

  local function first_prop(o, candidates)
    for _, n in ipairs(candidates) do
      local v = prop(o, n)
      if v ~= nil then return v, n end
    end
    return nil
  end

  local function array(a)
    if a == nil then return nil end
    if type(a) == "table" and getmetatable(a) == nil then return a end
    local out = {}
    local ok, err = pcall(function() a:ForEach(function(i, elem) out[i] = unwrap(elem) end) end)
    if not ok then log.once("warn", "TArray ForEach: " .. tostring(err)); return nil end
    return out
  end

  -- The soft object property's Lua form is unconfirmed, so several readings are tried and
  -- the first string that looks like an asset path wins. Returns the path and how it was read.
  local function soft_path(v)
    if v == nil then return nil end
    local tries = {
      { "string", function() return type(v) == "string" and v or nil end },
      { "ToString", function() return v:ToString() end },
      { "GetPathName", function() return v:GetPathName() end },
      { "GetAssetPathName", function() return text(v:GetAssetPathName()) end },
      { "AssetPathName", function() return text(v.AssetPathName) end },
      { "get():GetFullName", function() return v:get():GetFullName() end },
      { "tostring", function() return tostring(v) end },
    }
    for _, t in ipairs(tries) do
      local ok, s = pcall(t[2])
      if ok and type(s) == "string" and s:find("/", 1, true) and not s:find("^TrivialObject") then
        -- A full name looks like "Class /Path.Name"; LoadAsset wants the path part.
        return s:match("^%S+%s+(/%S+)$") or s, t[1]
      end
    end
    return nil
  end

  -- Loaded data assets. The game does not load them on PC and no subsystem instance
  -- exists, so we load them ourselves; LoadAsset must run on the game thread, which is
  -- where the poll runs.
  local assets = { triggers = nil, lightbar = nil }
  local last_load = {}
  local LOAD_RETRY_SECONDS = 30
  local MAX_LOAD_ATTEMPTS = 10
  local attempts = {}

  local function loaded_instance(class)
    for _, o in ipairs(find_all(class)) do
      if valid(o) and not tostring(safe("GetFullName", function() return o:GetFullName() end) or ""):find("Default__", 1, true) then return o end
    end
    return nil
  end

  local function try_load(path)
    if type(ue.LoadAsset) ~= "function" then log.once("warn", "LoadAsset is not available"); return end
    safe("LoadAsset " .. path, ue.LoadAsset, path)
  end

  local function summarize(asset, label, map_names)
    local parts = {}
    for _, m in ipairs(map_names) do
      local v = prop(asset, m)
      local n = v ~= nil and safe("length of " .. m, function() return #v end) or nil
      parts[#parts + 1] = ("%s=%s"):format(m, tostring(n))
    end
    log.info(("data: %s loaded: %s (%s)"):format(label, tostring(safe("GetFullName", function() return asset:GetFullName() end)), table.concat(parts, ", ")))
  end

  local function ensure_triggers()
    local a = loaded_instance(names.recon.trigger_data_asset)
    if not a then
      local cdo = static_find(names.recon.trigger_settings_cdo)
      -- An unloaded soft reference may report itself invalid, so read it without that check.
      local v = prop(cdo, names.recon.trigger_settings_prop, true)
      local path, how = soft_path(v)
      log.once("info", ("data: trigger asset path from %s.%s = %s (read via %s)"):format(names.recon.trigger_settings_cdo, names.recon.trigger_settings_prop, tostring(path), tostring(how)))
      if path then try_load(path); a = loaded_instance(names.recon.trigger_data_asset) end
    end
    if a then
      assets.triggers = a
      summarize(a, "trigger asset", names.recon.trigger_maps)
    end
  end

  local function ensure_lightbar()
    local a = loaded_instance(names.recon.lightbar_data)
    if not a then
      local cdo = static_find(names.recon.lightbar_subsystem_cdo)
      local v = prop(cdo, names.recon.lightbar_asset_prop, true)
      if v ~= nil then
        if valid(v) then
          a = v
          log.once("info", "data: light bar asset already loaded: " .. tostring(text(safe("GetFullName", function() return v:GetFullName() end))))
        else
          local path, how = soft_path(v)
          log.once("info", ("data: light bar asset path from %s.%s = %s (read via %s)"):format(names.recon.lightbar_subsystem_cdo, names.recon.lightbar_asset_prop, tostring(path), tostring(how)))
          if path then try_load(path); a = loaded_instance(names.recon.lightbar_data) end
        end
      else
        log.once("info", "data: no light bar asset reference on the subsystem default object; the probe lists loaded objects by name")
      end
    end
    if a then
      assets.lightbar = a
      summarize(a, "light bar asset", names.recon.lightbar_maps)
    end
  end

  -- Called every poll; each asset is attempted at most every 30 seconds until it loads.
  function self.ensure_assets()
    local now = clock()
    for label, fn in pairs{ triggers = ensure_triggers, lightbar = ensure_lightbar } do
      if not assets[label] and (attempts[label] or 0) >= MAX_LOAD_ATTEMPTS then
        log.once("warn", "data: giving up on loading the " .. label .. " asset after " .. MAX_LOAD_ATTEMPTS .. " attempts")
      elseif not assets[label] and (not last_load[label] or now - last_load[label] >= LOAD_RETRY_SECONDS) then
        last_load[label] = now
        attempts[label] = (attempts[label] or 0) + 1
        local ok, err = pcall(fn)
        if not ok then log.once("warn", "loading " .. label .. " data: " .. tostring(err)) end
      end
    end
  end

  function self.assets() return assets end

  local function find_weapon()
    local pc = find_first(names.guess.controller_class)
    if not pc then return nil end
    local pawn = prop(pc, names.guess.pawn_prop)
    if not valid(pawn) then return nil end
    local w = first_prop(pawn, names.guess.weapon_props)
    if valid(w) then return w, pawn end
    return nil, pawn
  end

  -- Class name of the player controller, for the probe's auto-run timer.
  function self.controller_class()
    local pc = find_first(names.guess.controller_class)
    if not pc then return nil end
    return text(safe("class name", function() return pc:GetClass():GetFName():ToString() end))
  end

  local waiting_logged = false

  function self.snapshot(opts)
    local snap = {}
    local weapon, pawn = find_weapon()
    if opts.triggers then
      -- No weapon means no reload in progress; otherwise an unequip mid-reload would hold the triggers forever.
      snap.reloading = false
      if weapon then
        -- How a weapon maps to an entry in the trigger asset's maps is unknown until the
        -- probe shows the key types, so no profile is read; only a mode the weapon itself exposes.
        local mode = first_prop(weapon, names.guess.mode_props)
        snap.weapon = { id = text(safe("GetFullName", function() return weapon:GetFullName() end)), mode = mode }
        local r = first_prop(weapon, names.guess.reload_props)
        if type(r) == "boolean" then snap.reloading = r end
      end
      if not (snap.weapon and snap.weapon.mode ~= nil) and not waiting_logged then
        waiting_logged = true
        log.info("triggers: waiting on data; no trigger profile or fire mode can be read for a weapon yet, so nothing is sent")
      end
      local dead = pawn and first_prop(pawn, names.guess.dead_props)
      if type(dead) == "boolean" then snap.dead = dead end
    end
    if opts.lightbar then
      local hp = pawn and first_prop(pawn, names.guess.health_props)
      local mx = pawn and first_prop(pawn, names.guess.max_health_props)
      if type(hp) == "number" and type(mx) == "number" and mx > 0 then snap.health = hp / mx end
    end
    return snap
  end

  -- The only write path in the mod. It is narrow on purpose: one property name, only on a valid
  -- object whose reflected class has it, only with a valid object value, never on a default object
  -- unless the caller says it is the only holder. A bad access kills the game and pcall cannot
  -- catch that, so every precondition is checked before the assignment.
  local WRITABLE = { XboxControllerData = true }
  function self.set(o, name, value, opts)
    opts = opts or {}
    if not WRITABLE[name] then return false, "refusing to write " .. tostring(name) .. ": not an allowed property" end
    if not valid(o) then return false, "object is not valid" end
    local full = text(safe("GetFullName", function() return o:GetFullName() end)) or ""
    if full:find("Default__", 1, true) and not opts.allow_default then return false, "refusing to write a default object" end
    local set = props_of(o)
    if set == nil then return false, "the class's properties cannot be reflected" end
    if set[name] == nil then return false, name .. " is not in the class's reflected property list" end
    if set[name] ~= "ObjectProperty" then return false, name .. " is " .. tostring(set[name]) .. ", not ObjectProperty" end
    if value == nil or type(value) == "string" or type(value) == "number" or type(value) == "boolean" then return false, "value is not an object" end
    if not M.is_real(value) or not valid(value) then return false, "value is not a valid object" end
    local ok, err = pcall(function() o[name] = value end)
    if not ok then return false, "write raised: " .. tostring(err) end
    return true, prop(o, name, true)
  end

  self.prop_type = prop_type
  self.find_first, self.find_all, self.static_find = find_first, find_all, static_find
  self.prop, self.safe, self.valid, self.unwrap, self.text = prop, safe, valid, unwrap, text
  self.props_of, self.array, self.soft_path = props_of, array, soft_path
  return self
end

return M
