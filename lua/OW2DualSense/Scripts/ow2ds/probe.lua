-- Writes numbered text reports of what the game exposes, so names can be confirmed
-- instead of guessed. Strictly read-only. It never raises, and caps its own run time
-- and file size. Safe on a build where none of the names exist.
local names = require("ow2ds.names")
local logic = require("ow2ds.probe_logic")
local dump_mod = require("ow2ds.dump")

local M = {}

local MAX_BYTES = 3 * 1024 * 1024
local MAX_SECONDS = 40
local SCAN_SECONDS = 12

function M.new(env)
  local g, log, ue = env.game, env.log, env.ue or {}
  local clock = env.clock or os.clock
  local open = env.open or io.open
  local glyphs = env.glyphs
  local self = {}

  local function exists(path)
    local f = open(path, "r")
    if f then pcall(f.close, f); return true end
    return false
  end

  local function members(cls, out)
    pcall(function() cls:ForEachProperty(function(p) out(2, "property " .. tostring(g.safe("full name", function() return p:GetFullName() end))) end) end)
    pcall(function() cls:ForEachFunction(function(f) out(2, "function " .. tostring(g.safe("full name", function() return f:GetFullName() end))) end) end)
  end

  local function find_class(class)
    if type(ue.StaticFindObject) ~= "function" then return nil end
    for _, pkg in ipairs(names.probe_packages) do
      local c = g.static_find("/Script/" .. pkg .. "." .. class)
      if c then return c end
    end
    return nil
  end

  -- One pass over every live object, capped by time, collecting what several sections need.
  local function scan(pawn_full, seconds)
    local pawn_path = pawn_full and pawn_full:match("^%S+%s+(.*)$")
    local s = { count = 0, finished = false, asset_hits = {}, oei = { classes = {}, input_objects = {} }, weapon = nil, supported = type(ue.ForEachUObject) == "function" }
    if not s.supported then return s end
    local deadline = clock() + seconds
    local stopped = false
    local ok = pcall(ue.ForEachUObject, function(obj)
      if stopped then return true end
      pcall(function()
        s.count = s.count + 1
        if s.count % 512 == 0 and clock() > deadline then stopped = true; return end
        -- A destroyed object must not be touched: a bad access kills the game and pcall cannot catch it.
        if not obj:IsValid() then return end
        local n = obj:GetFullName()
        if type(n) ~= "string" then return end
        if glyphs then glyphs.visit(obj, n) end
        local class, path = n:match("^(%S+)%s+(.*)$")
        class = class or "?"
        if class:find("^OEI") then
          s.oei.classes[class] = (s.oei.classes[class] or 0) + 1
          if logic.name_matches(path, logic.INPUT_WORDS) and #s.oei.input_objects < 60 then
            s.oei.input_objects[#s.oei.input_objects + 1] = { obj = obj, class = class, name = path }
          end
        end
        if #s.asset_hits < 100 and logic.name_matches(n, logic.ASSET_WORDS) then
          s.asset_hits[#s.asset_hits + 1] = { obj = obj, class = class, name = path }
        end
        if not s.weapon and pawn_path and class:lower():find("weapon", 1, true) and not n:find("Default__", 1, true) then
          local owned = path and path:find(pawn_path, 1, true)
          if not owned then
            local owner = g.prop(obj, "Owner")
            owned = owner ~= nil and g.text(g.safe("owner name", function() return owner:GetFullName() end)) == pawn_full
          end
          if owned then s.weapon = obj end
        end
      end)
    end)
    s.finished = ok and not stopped
    return s
  end

  function self.run(base_path, reason)
    local ok, result = pcall(function()
      local budget = logic.new_budget{ max_bytes = MAX_BYTES, max_seconds = MAX_SECONDS, clock = clock }
      local function out(indent, text) return budget:add(string.rep("  ", indent) .. text) end
      local D = dump_mod.new(g, budget)
      local DA = dump_mod.new(g, budget, { max_depth = 7, max_items = 400 })  -- data assets: every key and field

      out(0, "OW2DualSense probe report v2")
      out(0, "reason: " .. tostring(reason))
      out(0, "time: " .. os.date("%Y-%m-%d %H:%M:%S"))
      out(0, "controller class: " .. tostring(g.controller_class()))
      out(0, "")

      -- Try to have the data assets loaded before dumping them.
      g.ensure_assets()

      out(0, "== class members")
      for _, class in ipairs(names.probe_classes) do
        out(0, class)
        local inst = g.find_first(class)
        out(1, "instance: " .. (inst and tostring(D.full_name(inst)) or "none"))
        local cls = inst and g.safe("GetClass", function() return inst:GetClass() end) or find_class(class)
        if cls then out(1, "class: " .. tostring(D.full_name(cls))); members(cls, out) else out(1, "class: not found") end
      end

      out(0, "")
      out(0, "== enums (name = value)")
      for _, path in ipairs(names.enums) do
        local e = g.static_find(path)
        out(0, path .. ": " .. (e and "found" or "not found"))
        if e then
          local count = 0
          pcall(function()
            e:ForEachName(function(name, value)
              count = count + 1
              out(1, ("%s = %s"):format(tostring(g.text(name)), tostring(value)))
              if count > 200 then return true end
            end)
          end)
        end
      end

      out(0, "")
      out(0, "== data assets")
      local assets = g.assets()
      for _, label in ipairs{ "triggers", "lightbar" } do
        local a = assets[label]
        out(0, label .. ": " .. (a and tostring(D.full_name(a)) or "not loaded"))
        if a then DA.object(a, 1, { depth = 1, follow = false, seen = {} }) end
      end

      out(0, "")
      out(0, "== player")
      local pc = g.find_first(names.guess.controller_class)
      local pawn, pawn_full
      if not pc then out(0, "no player controller") else
        out(0, "controller: " .. tostring(D.full_name(pc)))
        local function keyword_dump(obj, stop, indent)
          local chain = D.class_chain(obj, stop)
          local list = {}
          for _, c in ipairs(chain) do list[#list + 1] = c.name end
          out(indent, "class chain: " .. table.concat(list, " > "))
          local classes = {}
          for _, c in ipairs(chain) do classes[#classes + 1] = c.cls end
          D.object(obj, indent, { classes = classes, depth = 1, follow = true, seen = {}, filter = function(nm) return logic.name_matches(nm, logic.GAMEPLAY_WORDS) end })
        end
        keyword_dump(pc, { Controller = true, PlayerController = true }, 1)
        pawn = g.prop(pc, names.guess.pawn_prop)
        if g.valid(pawn) then
          pawn_full = D.full_name(pawn)
          out(0, "pawn: " .. tostring(pawn_full))
          keyword_dump(pawn, { Character = true, Pawn = true }, 1)
        else
          out(0, "no pawn")
          pawn = nil
        end
      end

      local s = scan(pawn_full, math.min(SCAN_SECONDS, math.max(0, budget:remaining() - 2)))
      out(0, "")
      out(0, ("== object scan: %d objects, %s"):format(s.count, not s.supported and "ForEachUObject is not available" or (s.finished and "finished" or "stopped at the time cap")))
      out(0, "== weapon owned by the pawn")
      if s.weapon then
        out(0, "weapon: " .. tostring(D.full_name(s.weapon)))
        local chain = D.class_chain(s.weapon, { Actor = true })
        local classes = {}
        for _, c in ipairs(chain) do classes[#classes + 1] = c.cls end
        D.object(s.weapon, 1, { classes = classes, depth = 1, follow = true, seen = {}, filter = function(nm) return logic.name_matches(nm, logic.GAMEPLAY_WORDS) end })
      else
        out(0, "none found")
      end

      out(0, "")
      if glyphs then
        glyphs.note_scan(s.finished)
        glyphs.report{ D = D, g = g, budget = budget, out = out, asset_hits = s.asset_hits, oei = s.oei }
      end

      local path = logic.next_path(base_path, exists)
      local f, err = open(path, "w")
      if not f then log.warn("probe: cannot write " .. tostring(path) .. ": " .. tostring(err)); return nil end
      pcall(f.write, f, budget:text())
      pcall(f.close, f)
      log.info("probe: report written to " .. path)
      return path
    end)
    if not ok then log.warn("probe: run failed: " .. tostring(result)); return nil end
    return result
  end

  return self
end

return M
