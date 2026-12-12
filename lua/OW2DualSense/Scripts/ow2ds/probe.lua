-- Writes numbered text reports of what the game exposes, restricted to members the SDK headers
-- define. Strictly read-only. Every object lookup and property read goes through game.lua
-- (breadcrumb, denylist, reflection checks). The settings menu's nested row lists are the
-- exception: struct fields have no reflection to check against, so each list is walked as one
-- breadcrumbed step (a crash anywhere in it denies that whole walk next time), reading only the
-- header fields named in names.settings_fields, through a bounded walk (probe_logic.new_walk). It
-- never raises, caps its own run time and file size, and writes each line as it goes so a run that
-- never ends still leaves a partial report. No scans of the object array.
local names = require("ow2ds.names")
local logic = require("ow2ds.probe_logic")
local tabledump = require("ow2ds.tabledump")
local menu_rows = require("ow2ds.menu_rows")

local M = {}

local MAX_BYTES = 2 * 1024 * 1024
local MAX_SECONDS = 15
-- Settings-menu walk caps, per F8. The real asset list is 6 categories, about 20 groups and under
-- 100 rows (ow2ds_probe_4.txt, 2026-12-12), so these leave room without letting a bad size run on.
local WALK = { max_entries = 256, max_depth = 3, max_nodes = 1500, max_seconds = 5 }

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

  -- The settings menu, read only (docs/settings-integration.md, Level B). Answers two questions a
  -- play session cannot see: whether the PC row list holds the PS5 rows (ESetting 110 rumble, 209
  -- adaptive triggers, 210 light bar), and whether the open menu's own copy of the list drops them.
  local WATCH = { [110] = "ControllerRumble", [209] = "EnableAdaptiveTriggers", [210] = "EnableLightbar" }

  local function field(s, k)
    local ok, v = pcall(function() return g.unwrap(s[k]) end)
    if ok and v ~= nil then return v end
  end
  -- A legacy ESetting row has a null asset pointer: never ask a null or invalid object its name.
  local function name_of(o)
    if o == nil then return "none" end
    local vok, valid = pcall(function() return o:IsValid() end)
    if not vok or valid ~= true then return "none" end
    local ok, s = pcall(function() return g.text(o:GetFullName()) end)
    return ok and s or "?"
  end
  -- Every element handed over is unwrapped again through game.lua (UE4SS :get()).
  local function each(w, arr, depth, label, fn)
    w:each(arr, depth, label, function(e) fn(g.unwrap(e)) end)
  end
  -- The cuts added since `from`, as report lines; returns whether there were any.
  local function report_cuts(w, from, out, depth)
    local list = w:cuts()
    for i = from + 1, #list do out(depth, "cut: " .. list[i]) end
    return #list > from
  end

  local function rows(w, id, list_obj, out, depth)
    local arr = g.read(id, list_obj, "CombinedSettingsList")
    if arr == nil then out(depth, "CombinedSettingsList: not readable"); return end
    local from, found, numeric = #w:cuts(), {}, 0
    g.acc(id .. ".walk", "CombinedSettingsList", function()
      each(w, arr, 1, "CombinedSettingsList", function(cat)
        out(depth, "category " .. tostring(field(cat, "SettingCategory")))
        local groups = field(cat, "SubcategoryGroups")
        if groups == nil then return end
        each(w, groups, 2, "SubcategoryGroups", function(grp)
          out(depth + 1, ("group: subcategory %s (bUseSubcategoryEnum %s)"):format(
            tostring(field(grp, "SubcategoryEnum")), tostring(field(grp, "bUseSubcategoryEnum"))))
          local items = field(grp, "SettingItemsInGroup")
          if items == nil then return end
          each(w, items, 3, "SettingItemsInGroup", function(item)
            local st = field(item, "SettingToBuild")
            if st == nil then out(depth + 2, "item: SettingToBuild not readable"); return end
            local us = tonumber(field(st, "UserSettingToBuild"))
            if us then numeric = numeric + 1 end
            local mark = us and WATCH[us]
            if mark then found[us] = true end
            out(depth + 2, ("item: type %s, ESetting %s%s, asset %s"):format(tostring(field(st, "SettingType")),
              tostring(us), mark and (" <- " .. mark) or "", name_of(field(st, "SettingAssetToBuild"))))
          end)
        end)
      end)
    end)
    local truncated = report_cuts(w, from, out, depth)
    -- "NOT listed" only when every entry was seen and the ESetting values read as numbers; otherwise
    -- a missing row may just be one the walk could not read.
    local unsure = truncated and "unknown (the walk was cut)"
      or (numeric == 0 and "unknown (no ESetting value read as a number)") or nil
    for _, v in ipairs{ 110, 209, 210 } do
      out(depth, ("%s (%d): %s"):format(WATCH[v], v, found[v] and "listed" or unsure or "NOT listed"))
    end
  end

  local function live(id, classes)
    local list = {}
    for _, c in ipairs(classes) do
      for _, o in ipairs(g.find_all(id .. ":" .. c, c)) do
        local n = g.full_name(id .. ".name", o)
        if n and not n:find("Default__", 1, true) then list[#list + 1] = { o = o, name = n } end
      end
      if #list > 0 then break end
    end
    return list
  end

  local function settings_menu(out, seconds)
    out(0, "== settings menu (read only)")
    local w = logic.new_walk{ max_entries = WALK.max_entries, max_depth = WALK.max_depth, max_nodes = WALK.max_nodes,
      max_seconds = math.min(WALK.max_seconds, seconds), clock = clock }
    out(1, ("walk caps: %d entries per array, depth %d, %d elements in all, %g s"):format(
      WALK.max_entries, WALK.max_depth, WALK.max_nodes, math.min(WALK.max_seconds, seconds)))
    local toggles = g.group_game_settings()
    if toggles then
      out(1, ("game's toggles now: rumble=%s adaptive_triggers=%s lightbar=%s"):format(
        tostring(toggles.rumble), tostring(toggles.triggers), tostring(toggles.lightbar)))
    else
      out(1, "game's toggles: the settings object was not found")
    end
    local list = g.static_find("probe.settings.list", names.settings_list)
    out(1, names.settings_list .. ": " .. (list and "found" or "not found"))
    if list then rows(w, "probe.settings.rows", list, out, 2) end
    -- The live subsystem: its hidden tags hide OEI asset rows only (they carry the tags).
    for _, s in ipairs(live("probe.settings.subsystem", { "SettingsSubsystem_C", "OwSettingsSubsystem" })) do
      out(1, "subsystem " .. s.name)
      out(2, "CombinedSettingsList -> " .. name_of(g.read("probe.settings.subsystem.list", s.o, "CombinedSettingsList")))
      local tags = g.read("probe.settings.subsystem.hidden", s.o, "HiddenTags")
      if tags ~= nil then
        local from, n = #w:cuts(), 0
        g.acc("probe.settings.subsystem.hidden.walk", "HiddenTags", function()
          each(w, tags, 1, "HiddenTags", function(t) n = n + 1; out(2, "hidden tag " .. tostring(g.text(field(t, "TagName")))) end)
        end)
        out(2, ("%d hidden tags%s"):format(n, report_cuts(w, from, out, 2) and " (cut)" or ""))
      end
    end
    -- Our own rows (menu_rows.lua) live in the subsystem's OEI value maps. Read before any pak
    -- exists, this shows whether UE4SS can read those maps at all.
    local values = g.group_menu_rows(true)
    if values == nil then
      out(1, "OEI setting values: the settings subsystem was not found")
    else
      local tags = {}
      for t in pairs(values) do tags[#tags + 1] = t end
      table.sort(tags)
      out(1, ("OEI setting values: %d readable"):format(#tags))
      for i = 1, math.min(#tags, 3) do out(2, tags[i] .. " = " .. tostring(values[tags[i]])) end
      local ours = 0
      for _, r in ipairs(menu_rows.ROWS) do
        if values[r.tag] ~= nil then ours = ours + 1; out(2, r.tag .. " = " .. tostring(values[r.tag]) .. " -> " .. tostring(menu_rows.line(r, values[r.tag]))) end
      end
      if ours == 0 then out(1, "DualSense menu rows: none (the menu pak is not installed)") end
    end
    -- Only while the settings menu is open: the widget's own list and how many rows it built.
    local widgets = live("probe.settings.widget", { "SettingsMenu_BP_C", "SettingsMenuWidget" })
    if #widgets == 0 then out(1, "settings menu widget: none (open Options and press F8 to capture it)") end
    for _, wdg in ipairs(widgets) do
      out(1, "widget " .. wdg.name)
      for _, k in ipairs{ "UserSettings", "DisplayUserSettings" } do
        local arr = g.read("probe.settings.widget." .. k, wdg.o, k)
        local n = nil
        if arr ~= nil then pcall(function() n = arr:GetArrayNum() end) end
        out(2, k .. ": " .. tostring(n or (arr ~= nil and "readable, size unknown" or "not readable")))
      end
      local rl = g.read("probe.settings.widget.list", wdg.o, "RuntimeCombinedSettingsList")
      out(2, "RuntimeCombinedSettingsList -> " .. name_of(rl))
      if rl then rows(w, "probe.settings.widget.rows", rl, out, 3) end
    end
  end

  -- base_path: first report path; later ones are numbered beside it. Returns the path written, or nil.
  function self.run(base_path, reason)
    -- The file is opened first and written line by line: a run that hangs or dies leaves what it saw.
    local path = logic.next_path(base_path, exists)
    local f, err = open(path, "w")
    if not f then log.warn("probe: cannot write " .. tostring(path) .. ": " .. tostring(err)); return nil end
    local function sink(line)
      pcall(f.write, f, line .. "\n")
      if f.flush then pcall(f.flush, f) end
    end
    local budget = logic.new_budget{ max_bytes = MAX_BYTES, max_seconds = MAX_SECONDS, clock = clock, sink = sink }
    local ok, result = pcall(function()
      local function out(indent, text) return budget:add(string.rep("  ", indent) .. text) end

      out(0, "OW2DualSense probe report v4 (header-defined members only)")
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
      settings_menu(out, budget:remaining())
      if bc then bc:idle() end

      out(0, "")
      if glyphs then glyphs.report(out) end

    end)
    if bc then bc:idle() end
    local footer = budget:footer()
    if footer then sink(footer) end
    if not ok then sink("-- report ended early: the run failed: " .. tostring(result)) end
    pcall(f.close, f)
    if not ok then log.warn("probe: run failed (partial report in " .. path .. "): " .. tostring(result)); return nil end
    log.info("probe: report written to " .. path)
    return path
  end

  return self
end

return M
