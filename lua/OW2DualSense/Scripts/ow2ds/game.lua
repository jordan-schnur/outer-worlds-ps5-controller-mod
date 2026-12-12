-- UE4SS-facing reader: turns whatever the game exposes into a plain snapshot for the
-- poller. Every engine call goes through pcall, failures are logged once per message,
-- and nothing here may raise. Not unit-tested; see docs/lua-mod.md for what is unverified.
local names = require("ow2ds.names")

local M = {}

function M.new(env)
  local ue = env.ue or {}
  local log = env.log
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

  -- RemoteUnrealParam values need :get(); plain values pass through.
  local function unwrap(v)
    local t = type(v)
    if t == "userdata" or t == "table" then
      local ok, got = pcall(function() return v:get() end)
      if ok and got ~= nil then return got end
    end
    return v
  end

  local function prop(o, name)
    if o == nil then return nil end
    return unwrap(safe("read " .. name, function() return o[name] end))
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

  local function name_of(o)
    local s = safe("tostring", tostring, o)
    return s
  end

  local function read_profile(struct)
    if struct == nil then return nil end
    local p = {}
    local any = false
    for _, f in ipairs(names.recon.profile_fields) do
      p[f] = prop(struct, f)
      if p[f] ~= nil then any = true end
    end
    for _, f in ipairs(names.recon.profile_scalars_extra) do p[f] = prop(struct, f) end
    for _, f in ipairs(names.recon.profile_arrays) do p[f] = array(prop(struct, f)) end
    if not any then return nil end
    return p
  end

  local function read_lightbar_data(struct)
    if struct == nil then return nil end
    local d = {}
    for _, f in ipairs(names.recon.lightbar_fields) do d[f] = prop(struct, f) end
    for _, c in ipairs{ "BaseColour", "SecondaryColour" } do
      local v = d[c]
      if v ~= nil then d[c] = { R = prop(v, "R"), G = prop(v, "G"), B = prop(v, "B") } end
    end
    return d
  end

  local function find_weapon()
    local pc = find_first(names.guess.controller_class)
    if not pc then return nil end
    local pawn = prop(pc, names.guess.pawn_prop)
    if not valid(pawn) then return nil end
    local w = first_prop(pawn, names.guess.weapon_props)
    if valid(w) then return w, pawn end
    return nil, pawn
  end

  -- TMap lookup by the key's text; the real key type is unknown. An exact match wins,
  -- then a match after the last "::" or ".", then any substring, so "1" does not take "10".
  local function map_find(map, fragment)
    local exact, suffix, partial
    local ok, err = pcall(function()
      map:ForEach(function(k, v)
        local key = tostring(unwrap(k))
        if key == fragment then exact = unwrap(v); return true end
        if not suffix and key:match("([^:.]+)$") == fragment then suffix = unwrap(v) end
        if not partial and key:find(fragment, 1, true) then partial = unwrap(v) end
      end)
    end)
    if not ok then log.once("warn", "TMap ForEach: " .. tostring(err)) end
    if exact ~= nil then return exact end
    if suffix ~= nil then return suffix end
    return partial
  end

  local function weapon_profiles(weapon)
    local container = prop(weapon, names.recon.weapon_profiles_prop)
    if container == nil then
      -- Fall back to the data asset, keyed by something that resembles the weapon's class name.
      local cls = safe("GetClass", function() return weapon:GetClass():GetFName():ToString() end)
      if cls then
        for _, da in ipairs(find_all(names.recon.trigger_data_asset)) do
          local m = prop(da, names.recon.weapon_profiles_prop)
          if m ~= nil then container = map_find(m, cls); if container ~= nil then break end end
        end
      end
    end
    if container == nil then return nil, nil end
    return read_profile(prop(container, names.recon.fire_prop)), read_profile(prop(container, names.recon.alt_prop))
  end

  local function active_lightbar()
    local sub = find_first(names.recon.lightbar_subsystem)
    if not sub then return nil end
    local state = first_prop(sub, names.guess.lightbar_active_props)
    if state == nil then return nil end
    local label = tostring(state):match("([^:]+)$")
    for _, da in ipairs(find_all(names.recon.lightbar_data)) do
      local map = prop(da, names.recon.lightbar_states_prop)
      if map ~= nil then
        local data = map_find(map, label)
        if data ~= nil then return { name = label, data = read_lightbar_data(data) } end
      end
    end
    return nil
  end

  function self.snapshot(opts)
    local snap = {}
    local weapon, pawn = find_weapon()
    if opts.triggers then
      -- No weapon means no reload in progress; otherwise an unequip mid-reload would hold the triggers forever.
      snap.reloading = false
      if weapon then
        local fire, aim = weapon_profiles(weapon)
        snap.weapon = { id = name_of(safe("GetFullName", function() return weapon:GetFullName() end)), fire = fire, aim = aim, mode = first_prop(weapon, names.guess.mode_props) }
        local r = first_prop(weapon, names.guess.reload_props)
        if type(r) == "boolean" then snap.reloading = r end
      end
      local sub = find_first(names.recon.trigger_subsystem)
      local paused = sub and prop(sub, names.recon.paused_prop)
      if type(paused) == "boolean" then snap.paused = paused end
      local dead = pawn and first_prop(pawn, names.guess.dead_props)
      if type(dead) == "boolean" then snap.dead = dead end
    end
    if opts.lightbar then
      snap.lightbar = active_lightbar()
      if snap.lightbar then snap.lightbar.colour = opts.colour ~= "auto" and opts.colour or nil end
      local hp = pawn and first_prop(pawn, names.guess.health_props)
      local mx = pawn and first_prop(pawn, names.guess.max_health_props)
      if type(hp) == "number" and type(mx) == "number" and mx > 0 then snap.health = hp / mx end
    end
    return snap
  end

  -- Hooks are accelerators only: each one just asks for an early poll. A path the game
  -- does not have fails inside pcall and is logged once.
  function self.register_hooks(on_hook)
    if type(ue.RegisterHook) ~= "function" then return 0 end
    local n = 0
    for _, h in ipairs(names.recon.hooks) do
      local ok, err = pcall(ue.RegisterHook, h[1], function() end, function() pcall(on_hook) end)
      if ok then n = n + 1; log.debug("hook registered: " .. h[1]) else log.warn("hook not registered: " .. h[1] .. " (" .. tostring(err) .. ")") end
    end
    return n
  end

  self.find_first, self.find_all, self.prop, self.safe, self.valid, self.unwrap = find_first, find_all, prop, safe, valid, unwrap
  return self
end

return M
