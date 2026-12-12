-- Tries to switch button prompts to the PlayStation set. The first strategy is the
-- CommonInput plugin's own switch with a read-back; the second pokes properties and is
-- a last resort. All names are unverified (see names.lua); each step is logged.
local names = require("ow2ds.names")
local logic = require("ow2ds.glyph_logic")

local M = {}

-- EGamepadIconType lists XBOX then PS5 in the recon; the number is unverified.
M.PS5_VALUE = 1

function M.new(env)
  local g, log = env.game, env.log
  local clock = env.clock or os.clock
  local C = names.commonui
  local self = { gate = logic.new_gate{ interval = 5, refused_interval = 60 }, started = false, last_check = nil }

  local function text(v)
    if v == nil then return nil end
    local t = type(v)
    if t == "string" or t == "number" or t == "boolean" then return tostring(v) end
    local ok, s = pcall(function() return v:ToString() end)
    if ok and type(s) == "string" then return s end
    return tostring(v)
  end

  local function full_name(o)
    return g.safe("GetFullName", function() return o:GetFullName() end) or "?"
  end

  -- The class default object is not a local player's subsystem.
  local function subsystems()
    local out = {}
    for _, o in ipairs(g.find_all(C.subsystem_class)) do
      if g.valid(o) and not tostring(full_name(o)):find("Default__", 1, true) then out[#out + 1] = o end
    end
    return out
  end

  local function current_name(sub)
    return g.safe(C.get_name_fn, function() return text(sub[C.get_name_fn](sub)) end)
  end

  -- SetGamepadInputType takes an FName; try the string form first, then an explicit FName.
  local function set_name(sub, n)
    local ok = pcall(function() sub[C.set_name_fn](sub, n) end)
    if ok then return end
    if type(FName) == "function" then
      sub[C.set_name_fn](sub, FName(n))
    else
      error("SetGamepadInputType failed")
    end
  end

  -- Reads names from loaded controller-data objects and the platform settings; returns
  -- the discovered Sony names and a one-line summary of what the settings said.
  local function discover()
    local entries = {}
    for _, class in ipairs(C.controller_data_classes) do
      for _, o in ipairs(g.find_all(class)) do
        if g.valid(o) then
          local path = full_name(o)
          local gname = text(g.prop(o, C.gamepad_name_prop))
          log.info(("glyphs: controller data %s %s=%s"):format(path, C.gamepad_name_prop, tostring(gname)))
          entries[#entries + 1] = { path = path, name = gname }
        end
      end
    end
    local facts = {}
    for _, class in ipairs(C.platform_settings_classes) do
      local ps = g.find_first(class)
      if ps then
        local can = g.prop(ps, names.recon.glyph.can_change_prop)
        local default = text(g.prop(ps, C.default_name_prop))
        local data = g.prop(ps, C.controller_data_prop)
        local items = {}
        if data ~= nil then
          pcall(function() data:ForEach(function(i, e) items[#items + 1] = text(g.unwrap(e)) end) end)
        end
        facts[#facts + 1] = ("%s: %s=%s %s=%s %s=[%s]"):format(full_name(ps), names.recon.glyph.can_change_prop, tostring(can),
          C.default_name_prop, tostring(default), C.controller_data_prop, table.concat(items, ", "))
      end
    end
    local summary = #facts > 0 and table.concat(facts, "; ") or "no platform settings object found"
    log.info("glyphs: " .. summary)
    return logic.discover(entries), summary
  end

  local function ids(subs)
    local t = {}
    for i, s in ipairs(subs) do t[i] = full_name(s) end
    return table.concat(t, "|")
  end

  local function commonui(now)
    local subs = subsystems()
    if #subs == 0 then log.info("glyphs: no " .. C.subsystem_class .. " instance"); return false end
    local discovered, summary = discover()
    local cands = logic.candidates(discovered, C.sony_gamepad_names)
    local any, applied = false, nil
    for _, sub in ipairs(subs) do
      local r = logic.try_switch({ get = function() return current_name(sub) end, set = function(n) return set_name(sub, n) end }, cands)
      if r.ok then
        any, applied = true, r.name
        log.info(("glyphs: %s: gamepad name %s -> %s"):format(full_name(sub), tostring(r.before), r.name))
      else
        log.warn(("glyphs: switch refused on %s (tried %s; read back %s%s); %s. Likely %s is false or the Sony data is not registered for Windows."):format(
          full_name(sub), table.concat(r.tried, ","), tostring(r.after), r.restored and ", original restored" or "", summary, names.recon.glyph.can_change_prop))
      end
    end
    self.gate:record(now, ids(subs), { ok = any, name = applied })
    return any
  end

  -- Last resort: set an icon-type property on whatever glyph or settings objects exist.
  local function poke()
    for _, class in ipairs(names.guess.glyph_classes) do
      for _, obj in ipairs(g.find_all(class)) do
        if g.valid(obj) then
          local can = g.prop(obj, names.recon.glyph.can_change_prop)
          log.info(("glyphs: poke: %s has %s=%s"):format(full_name(obj), names.recon.glyph.can_change_prop, tostring(can)))
          if can ~= nil then
            for _, p in ipairs(names.guess.glyph_type_props) do
              local before = g.prop(obj, p)
              if before ~= nil then
                g.safe("set " .. p, function() obj[p] = M.PS5_VALUE end)
                local after = g.prop(obj, p)
                log.info(("glyphs: poke: %s.%s %s -> %s"):format(class, p, tostring(before), tostring(after)))
                if after == M.PS5_VALUE then return true end
              end
            end
          end
        end
      end
    end
    return false
  end

  local strategies = {
    { "CommonInput SetGamepadInputType with read-back", function(now) return commonui(now) end },
    { "icon-type property on glyph/settings objects", function() return poke() end },
  }

  function self.apply()
    self.started = true
    local now = clock()
    for i, s in ipairs(strategies) do
      log.info(("glyphs: strategy %d: %s"):format(i, s[1]))
      local ok, res = pcall(s[2], now)
      if not ok then log.warn("glyphs: strategy " .. i .. " raised: " .. tostring(res))
      elseif res then log.info("glyphs: strategy " .. i .. " applied"); return true end
    end
    log.warn("glyphs: no strategy applied; PlayStation prompts are not enabled")
    return false
  end

  -- Called on every poll; reads the name at most once a second and re-applies only when
  -- the gate says the Sony name was lost and the rate limit allows it.
  function self.maintain()
    if not self.started then return end
    local now = clock()
    if self.last_check and now - self.last_check < 1 then return end
    self.last_check = now
    local subs = subsystems()
    if #subs == 0 then return end
    if self.gate:due(now, current_name(subs[1]), ids(subs)) then
      log.info("glyphs: gamepad name changed or new instance; re-applying")
      self.apply()
    end
  end

  return self
end

return M
