-- Writes numbered text reports of what the game exposes, restricted to members the SDK headers
-- define. Strictly read-only. Every step goes through game.lua (breadcrumb, denylist, reflection
-- checks). It never raises, and caps its own run time and file size. No scans of the object array.
local names = require("ow2ds.names")
local logic = require("ow2ds.probe_logic")
local tabledump = require("ow2ds.tabledump")

local M = {}

local MAX_BYTES = 2 * 1024 * 1024
local MAX_SECONDS = 15

function M.new(env)
  local g, log, ue, bc = env.game, env.log, env.ue or {}, env.bc
  local clock = env.clock or os.clock
  local open = env.open or io.open
  local glyphs = env.glyphs
  local self = {}

  local function exists(path)
    local f = open(path, "r")
    if f then pcall(f.close, f); return true end
    return false
  end

  local function members(id, path, out)
    local cls = g.static_find(id, path)
    out(0, path .. ": " .. (cls and "found" or "not found"))
    if not cls then return end
    g.acc(id .. ".list", path, function()
      cls:ForEachProperty(function(p) out(1, "property " .. tostring(g.text(p:GetFullName()))) end)
      pcall(function() cls:ForEachFunction(function(f) out(1, "function " .. tostring(g.text(f:GetFullName()))) end) end)
    end)
  end

  -- base_path: first report path; later ones are numbered beside it. Returns the path written, or nil.
  function self.run(base_path, reason)
    local ok, result = pcall(function()
      local budget = logic.new_budget{ max_bytes = MAX_BYTES, max_seconds = MAX_SECONDS, clock = clock }
      local function out(indent, text) return budget:add(string.rep("  ", indent) .. text) end

      out(0, "OW2DualSense probe report v3 (header-defined members only)")
      out(0, "reason: " .. tostring(reason))
      out(0, "time: " .. os.date("%Y-%m-%d %H:%M:%S"))
      local pc, pc_id = g.controller()
      out(0, "player controller: " .. tostring(pc_id))
      if bc and bc.died then out(0, "previous run died during: " .. tostring(bc.died.raw)) end
      out(0, "")

      out(0, "== enums (name = value)")
      for _, path in ipairs(names.enums) do
        local e = g.static_find("probe.enum:" .. path, path)
        out(0, path .. ": " .. (e and "found" or "not found"))
        if e then
          local count = 0
          g.acc("probe.enum.list:" .. path, path, function()
            e:ForEachName(function(name, value)
              count = count + 1
              out(1, ("%s = %s"):format(tostring(g.text(name)), tostring(value)))
              if count > 64 then return true end
            end)
          end)
        end
      end

      out(0, "")
      out(0, "== class members")
      for _, path in ipairs(names.probe_classes) do members("probe.class:" .. path, path, out) end

      out(0, "")
      out(0, "== data assets as read into plain tables (the objects are not touched again)")
      local data = g.data()
      for _, label in ipairs{ "triggers", "lightbar" } do
        if data[label] then
          for _, l in ipairs(tabledump.lines(data[label], { label = label, max_lines = 3000 })) do out(1, l) end
        else
          out(1, label .. ": not loaded")
        end
      end

      out(0, "")
      out(0, "== live trace: each step of each polling group, with what it returned")
      local trace = {}
      g.set_trace(trace)
      for _, grp in ipairs{ { "release", g.group_release }, { "weapon", g.group_weapon }, { "lightbar", g.group_lightbar } } do
        trace[#trace + 1] = { id = "-- group", detail = grp[1], result = "" }
        local gok, snap = pcall(grp[2], pc)
        if bc then bc:idle() end
        if not gok then trace[#trace + 1] = { id = "raised", detail = grp[1], result = tostring(snap) } end
      end
      g.set_trace(nil)
      for _, t in ipairs(trace) do out(1, ("%s  %s  ->  %s"):format(t.id, t.detail, t.result)) end

      out(0, "")
      if glyphs then glyphs.report(out) end

      local path = logic.next_path(base_path, exists)
      local f, err = open(path, "w")
      if not f then log.warn("probe: cannot write " .. tostring(path) .. ": " .. tostring(err)); return nil end
      pcall(f.write, f, budget:text())
      pcall(f.close, f)
      log.info("probe: report written to " .. path)
      return path
    end)
    if bc then bc:idle() end
    if not ok then log.warn("probe: run failed: " .. tostring(result)); return nil end
    return result
  end

  return self
end

return M
