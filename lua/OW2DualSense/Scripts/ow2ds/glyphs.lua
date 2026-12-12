-- Button prompt icons: points the game's Xbox icon data at its own Sony icon data. The holder is
-- the one UGlobalUIData asset (Arkansas.hpp: XboxControllerData, SonyControllerData, both
-- UIndianaUIControllerIconsData*; the object dump shows it loaded at /Game/UI/GlobalUIData.GlobalUIData),
-- found by path with no scanning. Every precondition in glyph_swap.lua must hold, the original is
-- remembered, and F7 undoes it (and stops the automatic swapping until F7 swaps again). These are the only two writes the mod makes: the swap and its
-- restore, both through game.set on XboxControllerData.
local gs = require("ow2ds.glyph_swap")
local logic = require("ow2ds.probe_logic")
local names = require("ow2ds.names")
local datatables = require("ow2ds.datatables")
local auto_mod = require("ow2ds.glyph_auto")

local M = {}

function M.new(env)
  local g, log = env.game, env.log
  local clock = env.clock or os.clock
  local open = env.open or io.open
  local self = {
    book = gs.new_book(),
    auto = auto_mod.new(env.start or clock()),
    swapped = false,
    restored = false,
  }

  local function exists(path)
    local f = open(path, "r")
    if f then pcall(f.close, f); return true end
    return false
  end

  local function flush_log() pcall(function() io.stdout:flush() end) end

  local function holder() return g.static_find("glyphs.holder", names.paths.global_ui_data) end

  local function value_info(v)
    if v == nil then return { real = false } end
    local info = { real = true, valid = true }
    info.path = g.full_name("glyphs.valuepath", v)
    local chain = g.class_chain("glyphs.valueclass", v)
    info.class = chain[1]
    info.valid = info.path ~= nil
    info.text = info.path
    return info
  end

  local function describe(h)
    local d = { path = names.paths.global_ui_data, valid = h ~= nil, class = "GlobalUIData" }
    d.xbox = { reflected = h ~= nil and g.prop_type("glyphs.type.xbox", h, gs.XBOX) ~= nil, ptype = h and g.prop_type("glyphs.type.xbox", h, gs.XBOX) }
    d.sony = { reflected = h ~= nil and g.prop_type("glyphs.type.sony", h, gs.SONY) ~= nil, ptype = h and g.prop_type("glyphs.type.sony", h, gs.SONY) }
    d.xbox_value = value_info(h and g.read("glyphs.read.xbox", h, gs.XBOX, true))
    d.sony_value = value_info(h and g.read("glyphs.read.sony", h, gs.SONY, true))
    return d
  end

  -- The small report: opened first, flushed after every line, so a crash in the write leaves the
  -- intent on disk.
  local function open_report(base_dir)
    local path = logic.numbered_path(base_dir .. "ow2ds_glyphs", ".txt", exists)
    local f, err = open(path, "w")
    local r = { path = path }
    function r.line(text)
      if f then pcall(f.write, f, text .. "\n"); pcall(f.flush, f) end
    end
    function r.close() if f then pcall(f.close, f); f = nil end end
    if not f then log.warn("glyphs: cannot write " .. path .. ": " .. tostring(err)) else log.info("glyphs: report " .. path) end
    return r
  end

  local function say(rep, level, text)
    log[level]("glyphs: " .. text)
    if rep then rep.line(level .. ": " .. text) end
  end

  local function path_part(full) return datatables.asset_path(full) or full end

  -- Returns true if the write happened and read back as intended.
  function self.apply(base_dir, reason)
    if self.restored then return false end
    local rep = open_report(base_dir)
    local wrote = false
    local ok, err = pcall(function()
      say(rep, "info", "swap run: " .. tostring(reason))
      local h = holder()
      local d = describe(h)
      local r = gs.evaluate(d, self.book)
      say(rep, r.action == "swap" and "info" or "warn", ("%s: %s (%s)"):format(d.path, r.action, r.reason))
      if r.action ~= "swap" then return end
      local orig_path = d.xbox_value.path
      local sony = g.read("glyphs.read.sony", h, gs.SONY, true)
      -- Logged and flushed before the write so a crash is attributable.
      say(rep, "info", ("about to write %s.%s: %s -> %s"):format(d.path, gs.XBOX, tostring(orig_path), tostring(d.sony_value.path)))
      flush_log()
      local wok, after = g.set(h, gs.XBOX, sony)
      if not wok then say(rep, "warn", "write refused or failed: " .. tostring(after)); return end
      -- Recorded as soon as the write succeeded, so a failed read-back still leaves something to restore.
      self.book:record(d.path, true, orig_path, d.sony_value.path)
      self.swapped = true  -- so F7 can restore and the re-check watches it, even if the read-back below disagrees
      local after_path = g.full_name("glyphs.readback", after)
      if after_path ~= d.sony_value.path then
        say(rep, "warn", ("read-back mismatch: wanted %s, got %s"):format(tostring(d.sony_value.path), tostring(after_path)))
        return
      end
      wrote = true
      self.swapped = true
      say(rep, "info", ("wrote %s.%s: before %s, after %s"):format(d.path, gs.XBOX, tostring(orig_path), tostring(after_path)))
      say(rep, "info", "prompts may update only for newly created widgets; widgets already built keep the icons they resolved")
    end)
    if not ok then say(rep, "warn", "swap run raised: " .. tostring(err)) end
    rep.close()
    return wrote
  end

  -- Called every poll. Quiet while the objects are missing (no report file per attempt); once they are
  -- there, applies the swap under the preconditions of glyph_swap.lua, and afterwards re-checks read-only
  -- and re-applies if the game put the Xbox data back. Returns the decision, for the tests and the log.
  function self.auto_tick(base_dir)
    local now = clock()
    if not self.auto:due(now) then return nil end
    local decision
    local ok, err = pcall(function()
      local key = names.paths.global_ui_data
      local h = holder()
      if h == nil then decision = self.auto:decide("skip", true); log.once("info", "glyphs: waiting for " .. key .. " to exist"); return end
      local d = describe(h)
      local r = gs.evaluate(d, self.book)
      decision = self.auto:decide(r.action, self.book:can_reapply(key))
      if decision == "apply" then
        local first = not self.auto.done
        local wrote = self.apply(base_dir, first and "automatic, as soon as the icon data exists" or "re-apply: the game put the Xbox data back")
        if wrote and first then
          log.info(("glyphs: swap in place %.2f s after mod start (process clock %.2f s, wall clock %s)"):format(now - self.auto.start, now, os.date("%H:%M:%S")))
        end
        if wrote then self.auto:mark_done() end
      elseif decision == "in_place" then
        if not self.auto.done and self.swapped then self.auto:mark_done() end
      elseif decision == "wait" then
        log.once("info", ("glyphs: not swapping yet: %s"):format(r.reason))
      elseif decision == "stop" then
        log.once("warn", ("glyphs: not swapping: %s"):format(r.reason))
      elseif decision == "capped" then
        log.once("warn", "glyphs: the Xbox data went back again and the write limit is used up; not swapping again")
      end
    end)
    if not ok then log.once("warn", "glyphs: automatic check raised: " .. tostring(err)) end
    return decision
  end

  function self.level_changed() self.auto:level_changed() end

  -- Puts the original back, only where the property still holds what this mod wrote. The holder and
  -- the original icon data are looked up again by path (nothing is kept across ticks), and both must
  -- still be found and valid.
  function self.restore(base_dir)
    local rep = open_report(base_dir)
    local restored = 0
    local ok, err = pcall(function()
      local key = names.paths.global_ui_data
      local h = holder()
      local cur = h and g.read("glyphs.read.xbox", h, gs.XBOX, true)
      local cur_path = cur and g.full_name("glyphs.restore.cur", cur)
      local plan = self.book:restore_plan(function() return cur_path end)
      say(rep, "info", "restore run: " .. #plan .. " holder(s) to restore")
      for _, p in ipairs(plan) do
        local orig = g.static_find("glyphs.restore.orig", path_part(p.original_path or ""))
        local found = orig and g.full_name("glyphs.restore.origpath", orig)
        if not h or not orig or found ~= p.original_path then
          say(rep, "warn", ("the original icon data %s can no longer be found (found %s); not restoring"):format(tostring(p.original_path), tostring(found)))
        else
          say(rep, "info", ("about to write %s.%s: -> %s (restore)"):format(key, gs.XBOX, tostring(p.original_path)))
          flush_log()
          local wok, after = g.set(h, gs.XBOX, orig)
          if wok then restored = restored + 1; self.book:forget(key); say(rep, "info", "restored " .. key)
          else say(rep, "warn", "restore refused or failed: " .. tostring(after)) end
        end
      end
    end)
    if not ok then say(rep, "warn", "restore raised: " .. tostring(err)) end
    rep.close()
    self.restored = true
    self.swapped = false
    self.auto:suppress()
    return restored
  end

  -- F7 toggles: restore when swapped, apply again when restored.
  function self.toggle(base_dir)
    if self.swapped and not self.restored then return self.restore(base_dir) end
    self.restored = false
    self.auto:resume()
    return self.apply(base_dir, "F7")
  end

  -- Probe section: read-only. ------------------------------------------------------------

  function self.report(out)
    out(0, "== icon data holder (read-only)")
    local h = holder()
    local d = describe(h)
    out(1, "holder: " .. d.path .. (h and "" or "  (not found)"))
    out(1, ("XboxControllerData: reflected=%s type=%s value=%s class=%s"):format(tostring(d.xbox.reflected), tostring(d.xbox.ptype), tostring(d.xbox_value.path), tostring(d.xbox_value.class)))
    out(1, ("SonyControllerData: reflected=%s type=%s value=%s class=%s"):format(tostring(d.sony.reflected), tostring(d.sony.ptype), tostring(d.sony_value.path), tostring(d.sony_value.class)))
    if h then
      local m = g.read("glyphs.read.mouse", h, "PCMouseData", true)
      out(1, "PCMouseData: " .. tostring(m and g.full_name("glyphs.mousepath", m)))
    end
    local r = gs.evaluate(d, self.book)
    out(1, ("decision now: %s (%s)"):format(r.action, r.reason))
    out(1, ("swapped by this mod: %s, restored: %s"):format(tostring(self.swapped), tostring(self.restored)))
  end

  return self
end

return M
