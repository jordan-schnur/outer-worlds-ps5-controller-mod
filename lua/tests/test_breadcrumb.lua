package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local bc_mod = require("ow2ds.breadcrumb")
local stager = require("ow2ds.stager")
local log = require("ow2ds.log")

-- in-memory file system
local function fs()
  local f = { files = {}, opens = {} }
  f.open = function(path, mode)
    if mode == "r" then
      if f.files[path] == nil then return nil end
      return { read = function() return f.files[path] end, close = function() end }
    end
    f.files[path] = ""
    local h = { pos = 0 }
    function h:seek(whence, off) self.pos = off or 0; return self.pos end
    function h:write(s)
      local cur = f.files[path]
      f.files[path] = cur:sub(1, self.pos) .. s .. cur:sub(self.pos + #s + 1)
      self.pos = self.pos + #s
      return self
    end
    function h:flush() f.flushes = (f.flushes or 0) + 1 end
    function h:close() end
    f.opens[#f.opens + 1] = path
    return h
  end
  return f
end
local function mk(f)
  local printed = {}
  local L = log.new{ print = function(m) printed[#printed + 1] = m end, level = "debug" }
  return bc_mod.new{ open = f.open, dir = "D/", log = L }, printed
end
local function crumb(f) return (f.files["D/ow2ds_breadcrumb.txt"] or ""):match("^%s*(.-)%s*$") end

-- fresh start: idle, nothing died
local f = fs()
local bc, printed = mk(f)
H.eq(bc:start(), nil, "first run: nothing died")
H.eq(crumb(f), "idle", "starts idle")

-- a step is recorded before it runs and cleared after the group
local seen
local r = bc:step("weapon.pawn", "Controller.Pawn", function() seen = crumb(f); return 42 end)
H.eq(r, 42, "step returns its result")
H.eq(seen, "weapon.pawn|Controller.Pawn", "the crumb names the step while it runs")
H.eq(crumb(f), "weapon.pawn|Controller.Pawn", "and stays until the group ends")
bc:idle()
H.eq(crumb(f), "idle", "cleared to idle")
H.eq(#f.files["D/ow2ds_breadcrumb.txt"], bc_mod.WIDTH, "rewritten in place at a fixed width, so a shorter step leaves no residue")
H.eq(#f.opens, 1, "the file is opened once")
H.truthy(f.flushes and f.flushes >= 3, "flushed on every write")

-- a Lua error inside a step is logged, does not deny, and does not raise
local before_denied = bc:denied("x.err")
H.eq((bc:step("x.err", "d", function() error("boom") end)), nil, "error returns nil")
H.eq(bc:denied("x.err"), before_denied, "a Lua error is not a crash and denies nothing")

-- previous run died: logged prominently, step denied, denylist persisted, crumb reset
bc:enter("weapon.mode", "PrimaryMode.FireMode")
local f2 = fs()
f2.files = { ["D/ow2ds_breadcrumb.txt"] = f.files["D/ow2ds_breadcrumb.txt"] }
local bc2, printed2 = mk(f2)
local died = bc2:start()
H.eq(died.id, "weapon.mode", "died step id"); H.eq(died.detail, "PrimaryMode.FireMode", "died step detail")
local found = false
for _, m in ipairs(printed2) do if m:find("previous run died during: weapon.mode|PrimaryMode.FireMode", 1, true) and m:find("error", 1, true) then found = true end end
H.truthy(found, "logged at error level with the step")
H.eq(bc2:denied("weapon.mode"), true, "the step is denied this run")
H.eq(bc2:enter("weapon.mode", "again"), false, "and cannot be entered")
H.eq((bc2:step("weapon.mode", "again", function() error("must not run") end)), nil, "nor run")
H.eq(f2.files["D/ow2ds_denylist.txt"], "weapon.mode\n", "denylist persisted")
H.eq(crumb(f2), "idle", "crumb reset to idle after attribution")
H.eq(bc2:denied("weapon.pawn"), false, "other steps stay enabled")

-- the denylist survives the next run; a clean run adds nothing
local f3 = fs()
f3.files = { ["D/ow2ds_denylist.txt"] = f2.files["D/ow2ds_denylist.txt"], ["D/ow2ds_breadcrumb.txt"] = "idle" }
local bc3 = mk(f3)
H.eq(bc3:start(), nil, "clean run: nothing died")
H.eq(bc3:denied("weapon.mode"), true, "denylist loaded")
-- a second crash adds a second entry, keeps the first
bc3:enter("release.reloading", "Weapon.IsReloading")
local f4 = fs()
f4.files = { ["D/ow2ds_denylist.txt"] = f3.files["D/ow2ds_denylist.txt"], ["D/ow2ds_breadcrumb.txt"] = f3.files["D/ow2ds_breadcrumb.txt"] }
local bc4 = mk(f4); bc4:start()
H.eq(f4.files["D/ow2ds_denylist.txt"], "release.reloading\nweapon.mode\n", "both steps denied, sorted")
-- a crumb with no detail
local f5 = fs(); f5.files = { ["D/ow2ds_breadcrumb.txt"] = "lonely" }
local bc5 = mk(f5); H.eq(bc5:start().id, "lonely", "id without detail")
-- an unwritable directory never raises
local bad = bc_mod.new{ open = function() return nil end, dir = "X/", log = log.new{ level = "off" } }
H.truthy(pcall(function() bad:start(); bad:enter("a", "b"); bad:idle() end), "no file system: no raise")
H.eq(bad:enter("a", "b"), true, "and the step is allowed (nothing to attribute to, but nothing blocked)")

-- write volume: a steady poll is a handful of steps
local f6 = fs(); local bc6 = mk(f6); bc6:start()
local w0 = bc6.writes
for _ = 1, 4 do bc6:enter("a", "x"); bc6:enter("b", "y"); bc6:enter("c", "z"); bc6:idle() end
H.eq(bc6.writes - w0, 16, "one write per step plus one idle per group")

-- stager
local st = stager.new({ { id = "data", enabled = true, after = 5 }, { id = "triggers", enabled = true, after = 10 }, { id = "release", enabled = false, after = 15 }, { id = "lightbar", enabled = true, after = 20 } }, 100)
H.eq(st:active("data", 104), false, "before its time"); H.eq(st:active("data", 105), true, "at its time")
H.eq(st:active("release", 200), false, "disabled by its flag"); H.eq(st:active("nope", 200), false, "unknown stage")
H.list_eq(st:newly_active(106), { "data" }, "announced once"); H.list_eq(st:newly_active(107), {}, "not again")
H.list_eq(st:newly_active(125), { "triggers", "lightbar" }, "in order, disabled stage skipped")
st:fail("triggers"); H.eq(st:active("triggers", 200), false, "a failed stage is off"); H.eq(st:active("lightbar", 200), true, "the others continue")
H.done("breadcrumb")
