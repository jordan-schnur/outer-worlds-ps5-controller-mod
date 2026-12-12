-- Button prompt icons: points the game's Xbox icon data at its own Sony icon data.
-- The mechanism is inferred from names in the executable, not observed, so the swap only
-- runs when every precondition in glyph_swap.lua holds, remembers what it replaced, and can
-- be undone. These are the only two writes the mod makes: the swap and its restore, both
-- through game.set on XboxControllerData. The probe's section here is read-only.
local gs = require("ow2ds.glyph_swap")
local logic = require("ow2ds.probe_logic")

local M = {}

M.RECHECK_SECONDS = 30
M.MAX_TARGETS = 8
M.SCAN_SECONDS = 12

function M.new(env)
  local g, log, ue = env.game, env.log, env.ue or {}
  local clock = env.clock or os.clock
  local open = env.open or io.open
  local self = {
    book = gs.new_book(),
    timer = gs.new_timer(M.RECHECK_SECONDS),
    classes = {},        -- classes found to declare one of the target properties
    class_seen = {},
    scanned = false,     -- a walk over every live class has been made (complete or not)
    complete = false,
    swapped = false,
    restored = false,
    holders = {},        -- path -> { default } for holders this mod wrote; object handles are never kept across ticks
    seen = {},           -- every holder path a run has evaluated, whatever it decided
    rechecks_applied = 0,
  }

  local function exists(path)
    local f = open(path, "r")
    if f then pcall(f.close, f); return true end
    return false
  end

  local function flush_log() pcall(function() io.stdout:flush() end) end

  -- Walking classes ------------------------------------------------------------------

  -- Called for every live object by the scan; picks out the classes declaring a target property.
  function self.visit(obj, full)
    local tok = full:match("^(%S+)")
    if not gs.is_class_token(tok) or gs.skip_class(full) or self.class_seen[full] then return end
    local props, any = {}, false
    pcall(function()
      obj:ForEachProperty(function(p)
        local nm = g.text(g.safe("property name", function() return p:GetFName():ToString() end))
        if nm and gs.TARGET_PROPS[nm] then
          local pf = g.text(g.safe("property full name", function() return p:GetFullName() end)) or ""
          props[nm] = pf:match("^(%S+)") or "?"
          any = true
        end
      end)
    end)
    if any then
      self.class_seen[full] = true
      self.classes[#self.classes + 1] = { full = full, short = gs.class_short(full), props = props }
    end
  end

  function self.note_scan(finished) self.scanned = true; self.complete = finished end

  -- A walk of its own, used when the probe has not already made one.
  local function ensure_classes()
    if self.scanned then return end
    self.scanned = true
    if type(ue.ForEachUObject) ~= "function" then log.warn("glyphs: ForEachUObject is not available; cannot find the icon data classes"); return end
    local deadline, count, stopped = clock() + M.SCAN_SECONDS, 0, false
    local ok = pcall(ue.ForEachUObject, function(obj)
      if stopped then return true end
      pcall(function()
        count = count + 1
        if count % 512 == 0 and clock() > deadline then stopped = true; return end
        if not obj:IsValid() then return end
        local n = obj:GetFullName()
        if type(n) == "string" then self.visit(obj, n) end
      end)
    end)
    self.complete = ok and not stopped
    log.info(("glyphs: class walk over %d objects %s; %d class(es) declare the icon data properties"):format(count, self.complete and "finished" or "stopped at the time cap", #self.classes))
  end

  -- Fresh instances (and default objects) of the classes found; handles are never kept across calls.
  local function holder_objects()
    local out, seen = {}, {}
    for _, c in ipairs(self.classes) do
      local list = g.find_all(c.short)
      local cdo = g.static_find(gs.cdo_path(c.full) or "")
      if cdo then list[#list + 1] = cdo end
      for _, o in ipairs(list) do
        if g.valid(o) then
          local path = g.text(g.safe("GetFullName", function() return o:GetFullName() end))
          if path and not seen[path] then seen[path] = true; out[#out + 1] = { obj = o, path = path, class = c } end
        end
      end
    end
    return out
  end

  local function value_info(v)
    if v == nil then return { real = false } end
    local info = { real = true, valid = g.valid(v) }
    info.path = g.text(g.safe("GetFullName", function() return v:GetFullName() end))
    info.class = g.text(g.safe("class name", function() return v:GetClass():GetFName():ToString() end))
    local soft = g.soft_path(v)
    info.text = info.path or soft or g.text(v)
    return info
  end

  local function describe(h)
    local o = h.obj
    local d = { path = h.path, is_default = gs.is_default_path(h.path), valid = g.valid(o), class = h.class.short }
    d.xbox = { reflected = g.prop_type(o, gs.XBOX) ~= nil, ptype = g.prop_type(o, gs.XBOX) }
    d.sony = { reflected = g.prop_type(o, gs.SONY) ~= nil, ptype = g.prop_type(o, gs.SONY) }
    d.xbox_value = value_info(g.prop(o, gs.XBOX, true))
    d.sony_value = value_info(g.prop(o, gs.SONY, true))
    return d
  end

  -- The small report: opened first, flushed after every line, so a crash in the write
  -- leaves the intent on disk.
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

  -- The write -------------------------------------------------------------------------

  local function do_swap(h, d, rep)
    local o = h.obj
    local orig = g.prop(o, gs.XBOX, true)
    local sony = g.prop(o, gs.SONY, true)
    -- Logged and flushed before the write so a crash is attributable.
    say(rep, "info", ("about to write %s.%s: %s -> %s"):format(h.path, gs.XBOX, tostring(d.xbox_value.path), tostring(d.sony_value.path)))
    flush_log()
    local ok, after = g.set(o, gs.XBOX, sony, { allow_default = d.is_default })
    if not ok then say(rep, "warn", "write refused or failed: " .. tostring(after)); return false end
    -- Recorded as soon as the write succeeded, so a failed read-back still leaves something to restore and a cap on retries.
    self.book:record(h.path, orig, d.xbox_value.path, d.sony_value.path)
    self.holders[h.path] = { default = d.is_default }
    local after_path = g.text(g.safe("GetFullName", function() return after:GetFullName() end))
    if after_path ~= d.sony_value.path then
      say(rep, "warn", ("read-back mismatch on %s: wanted %s, got %s"):format(h.path, tostring(d.sony_value.path), tostring(after_path)))
      return false
    end
    say(rep, "info", ("wrote %s.%s: before %s, after %s"):format(h.path, gs.XBOX, tostring(d.xbox_value.path), tostring(after_path)))
    return true
  end

  -- base_dir: where the numbered report goes. Returns true if anything was written.
  function self.apply(base_dir, reason)
    if self.restored then return false end
    local rep = open_report(base_dir)
    local wrote = false
    local ok, err = pcall(function()
      say(rep, "info", "swap run: " .. tostring(reason))
      ensure_classes()
      say(rep, "info", ("class walk %s; %d class(es): %s"):format(self.complete and "complete" or "incomplete or not run", #self.classes, (function()
        local t = {}; for _, c in ipairs(self.classes) do t[#t + 1] = c.full end; return table.concat(t, "; ")
      end)()))
      local list = holder_objects()
      for _, h in ipairs(list) do h.is_default = gs.is_default_path(h.path) end
      local targets = gs.select_targets(list, M.MAX_TARGETS)
      say(rep, "info", ("%d holder object(s) found, %d selected (default objects only when nothing else holds the properties)"):format(#list, #targets))
      if #list > #targets and #targets == M.MAX_TARGETS then say(rep, "warn", "more holders than the cap of " .. M.MAX_TARGETS .. "; the rest are left alone") end
      for _, h in ipairs(targets) do
        self.seen[h.path] = true
        local d = describe(h)
        local r = gs.evaluate(d, self.book)
        if r.action == "swap" and self.holders[h.path] and not self.book:can_reapply(h.path) then
          r = { action = "skip", reason = "the game reverted this holder after three writes; leaving it alone" }
        end
        say(rep, r.action == "swap" and "info" or "warn", ("%s: %s (%s)"):format(h.path, r.action, r.reason))
        if r.action == "swap" and do_swap(h, d, rep) then wrote = true end
      end
      if wrote then
        self.swapped = true
        say(rep, "info", "prompts may update only for newly created widgets; widgets already built keep the icons they resolved")
      end
    end)
    if not ok then say(rep, "warn", "swap run raised: " .. tostring(err)) end
    rep.close()
    self.timer.last = clock()  -- the first re-check is a full interval after a run
    return wrote
  end

  -- Read-only check every 30 s that the swap is in place; a holder not seen before gets the same
  -- preconditions. A holder that evaluated and was skipped is not "new", and re-check runs are bounded.
  function self.recheck(base_dir)
    if not self.swapped or self.restored or not self.timer:due(clock()) then return end
    local ok, err = pcall(function()
      local list = holder_objects()
      local fresh = false
      for _, h in ipairs(list) do
        h.is_default = gs.is_default_path(h.path)
        if self.holders[h.path] then
          local cur_obj = g.prop(h.obj, gs.XBOX, true)
          local cur = cur_obj and g.text(g.safe("GetFullName", function() return cur_obj:GetFullName() end)) or nil
          if cur == nil then
            log.once("warn", "glyphs: " .. h.path .. " " .. gs.XBOX .. " is unreadable on re-check")
          elseif self.book:state(h.path, cur) == "reverted" then
            log.once("warn", "glyphs: " .. h.path .. " no longer holds the swapped icon data (now " .. tostring(cur) .. ")")
            if self.book:can_reapply(h.path) then fresh = true end
          end
        elseif not h.is_default and not self.seen[h.path] then
          fresh = true
        end
      end
      if fresh and self.rechecks_applied < 3 then
        self.rechecks_applied = self.rechecks_applied + 1
        log.info("glyphs: a new or reverted icon data holder appeared; re-applying under the same preconditions")
        self.apply(base_dir, "re-check")
      end
    end)
    if not ok then log.once("warn", "glyphs: re-check raised: " .. tostring(err)) end
  end

  -- Puts the original back, only where the property still holds what this mod wrote. Handles from
  -- the swap are not trusted: the holder and the original icon data are looked up again by path
  -- (the original may have been freed once nothing pointed at it), and both must still be valid.
  function self.restore(base_dir)
    local rep = open_report(base_dir)
    local count = 0
    local ok, err = pcall(function()
      local fresh = {}
      for _, h in ipairs(holder_objects()) do fresh[h.path] = h.obj end
      local plan = self.book:restore_plan(function(path)
        local obj = fresh[path]
        if not obj then return nil end
        local cur = g.prop(obj, gs.XBOX, true)
        return cur and g.text(g.safe("GetFullName", function() return cur:GetFullName() end)) or nil
      end)
      say(rep, "info", "restore run: " .. #plan .. " holder(s) to restore")
      for _, p in ipairs(plan) do
        local h = self.holders[p.path] or {}
        local orig_path = (p.original_path or ""):match("^%S+%s+(.*)$") or p.original_path
        local orig = orig_path and g.static_find(orig_path) or nil
        local found = orig and g.text(g.safe("GetFullName", function() return orig:GetFullName() end))
        if not orig or found ~= p.original_path then
          say(rep, "warn", ("%s: the original icon data object %s can no longer be found (found %s); not restoring"):format(p.path, tostring(p.original_path), tostring(found)))
        else
          say(rep, "info", ("about to write %s.%s: -> %s (restore)"):format(p.path, gs.XBOX, tostring(p.original_path)))
          flush_log()
          local wok, after = g.set(fresh[p.path], gs.XBOX, orig, { allow_default = h.default })
          if wok then count = count + 1; self.book:forget(p.path); self.holders[p.path] = nil; say(rep, "info", "restored " .. p.path)
          else say(rep, "warn", "restore refused or failed: " .. tostring(after)) end
        end
      end
    end)
    if not ok then say(rep, "warn", "restore raised: " .. tostring(err)) end
    rep.close()
    self.restored = true
    self.swapped = false
    return count
  end

  -- F7 toggles: restore when swapped, apply again when restored.
  function self.toggle(base_dir)
    if self.swapped and not self.restored then return self.restore(base_dir) end
    self.restored = false
    return self.apply(base_dir, "F7")
  end

  -- Probe section: read-only. -----------------------------------------------------------

  function self.report(ctx)
    local D, out = ctx.D, ctx.out
    out(0, "== glyph investigation (read-only)")
    out(0, ("classes declaring %s: %d (class walk %s)"):format(table.concat({ gs.XBOX, gs.SONY, "Ps5ButtonReplacement" }, ", "), #self.classes, self.complete and "complete" or "incomplete or not run"))
    for _, c in ipairs(self.classes) do
      local ps = {}
      for k, v in pairs(c.props) do ps[#ps + 1] = k .. ":" .. v end
      table.sort(ps)
      out(1, c.full .. "  [" .. table.concat(ps, ", ") .. "]")
    end

    out(0, "-- holder objects of those classes (instances and default objects)")
    local list = holder_objects()
    if #list == 0 then out(1, "none found") end
    for i, h in ipairs(list) do
      if ctx.budget:exhausted() or i > 40 then out(1, "(more omitted)"); break end
      out(1, h.path)
      local chain = D.class_chain(h.obj, {})
      local names = {}
      for _, c in ipairs(chain) do names[#names + 1] = c.name end
      out(2, "class chain: " .. table.concat(names, " > "))
      if h.class.props[gs.XBOX] or h.class.props[gs.SONY] then
        for _, pn in ipairs{ gs.XBOX, gs.SONY } do
          local v = g.prop(h.obj, pn, true)
          out(2, ("%s (%s) = %s"):format(pn, tostring(h.class.props[pn]), v and tostring(D.full_name(v)) or "<absent>"))
        end
        for _, pn in ipairs{ gs.XBOX, gs.SONY } do
          local v = g.prop(h.obj, pn, true)
          if v ~= nil and g.valid(v) then
            out(2, "full property dump of " .. pn .. " object:")
            D.object(v, 3, { depth = 3, follow = false, seen = {}, supers = true })
          end
        end
      end
      if h.class.props.Ps5ButtonReplacement then
        out(2, "Ps5ButtonReplacement holder, full property dump:")
        D.object(h.obj, 3, { depth = 2, follow = false, seen = {}, supers = true })
      end
    end

    out(0, "-- live objects of class IndianaUIControllerIconsData")
    local icons = g.find_all("IndianaUIControllerIconsData")
    if #icons == 0 then out(1, "none found") end
    for i, o in ipairs(icons) do
      if ctx.budget:exhausted() or i > 20 then out(1, "(more omitted)"); break end
      out(1, tostring(D.full_name(o)))
      D.object(o, 2, { depth = 3, follow = false, seen = {}, supers = true })
    end

    out(0, "-- OEI classes by instance count")
    local keys = {}
    for k in pairs(ctx.oei.classes) do keys[#keys + 1] = k end
    table.sort(keys)
    if #keys == 0 then out(1, "none found") end
    for _, k in ipairs(keys) do out(1, ("%s: %d"):format(k, ctx.oei.classes[k])) end

    out(0, "-- OEI setting objects whose path or name matches " .. table.concat(logic.INPUT_WORDS, ", "))
    if #ctx.oei.input_objects == 0 then out(1, "none found") end
    for i, h in ipairs(ctx.oei.input_objects) do
      if ctx.budget:exhausted() or i > 40 then out(1, "(more omitted)"); break end
      out(1, ("%s %s"):format(h.class, h.name))
      D.object(h.obj, 2, { depth = 3, follow = false, seen = {} })
    end

    out(0, "-- loaded objects whose name contains " .. table.concat(logic.ASSET_WORDS, ", "))
    if #ctx.asset_hits == 0 then out(1, "none found") end
    for i, h in ipairs(ctx.asset_hits) do
      if ctx.budget:exhausted() or i > 60 then out(1, "(more omitted)"); break end
      out(1, ("%s %s"):format(h.class, h.name))
      D.object(h.obj, 2, { depth = 3, follow = false, seen = {}, supers = true })
    end
  end

  return self
end

return M
