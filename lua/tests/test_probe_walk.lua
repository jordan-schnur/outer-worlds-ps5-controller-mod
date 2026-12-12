package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local F = require("fakes")
local log = require("ow2ds.log")
local game_mod = require("ow2ds.game")
local probe_mod = require("ow2ds.probe")
local names = require("ow2ds.names")
local pl = require("ow2ds.probe_logic")

local L = log.new{ print = function() end, level = "off" }

-- The F8 hang (2026-12-12 12:58, breadcrumb probe.settings.rows.walk): the walk relied on UE4SS's
-- TArray:ForEach stopping when the callback returns true, which UE4SS does not document. This fake
-- is the worst case: ForEach ignores the return value, and the array claims a huge size. It stops on
-- its own after LIMIT visits so a red test ends instead of hanging the suite.
local LIMIT = 200000
local visits = 0
local function hostile(count, element)
  local a = {}
  function a.GetArrayNum() return count end
  function a.ForEach(_, cb)
    for i = 1, math.min(count, LIMIT) do visits = visits + 1; cb(i, { get = function() return element(i) end }) end
  end
  return setmetatable(a, { __index = function(_, i)
    if type(i) == "number" and i >= 1 and i <= count then visits = visits + 1; return { get = function() return element(i) end } end
  end })
end

-- A list whose category points back at the outer list: categories of categories, without end.
local self_ref
self_ref = hostile(10 ^ 9, function(i)
  return { SettingCategory = i, SubcategoryGroups = self_ref,
           SettingItemsInGroup = self_ref, SettingToBuild = { SettingType = 0, UserSettingToBuild = i } }
end)

local list_cls = F.class("Class /Script/Arkansas.OwSettingsList", { { "CombinedSettingsList", "ArrayProperty" } })
local list = F.object({ CombinedSettingsList = self_ref }, { path = "OwSettingsList " .. names.settings_list, cls = list_cls })
local ue = {
  FindFirstOf = function() return nil end, FindAllOf = function() return {} end,
  StaticFindObject = function(p) if p == names.settings_list then return list end end,
}

local files, writes_seen_during_walk = {}, nil
local function open(path, mode)
  if mode == "r" then return nil end
  files[path] = ""
  return { write = function(_, s) files[path] = files[path] .. s end, flush = function() end, close = function() end }
end
-- Peek at the file while the walk runs: a partial report must already be on disk.
local peek = self_ref.GetArrayNum
self_ref.GetArrayNum = function(...)
  if writes_seen_during_walk == nil then writes_seen_during_walk = files["R/probe.txt"] or "" end
  return peek(...)
end

local g = game_mod.new{ ue = ue, log = L, clock = function() return 0 end }
local t = 0
local p = probe_mod.new{ game = g, log = L, ue = ue, open = open, clock = function() t = t + 0.0001; return t end }

collectgarbage("collect")
local kb_before = collectgarbage("count")
local cpu = os.clock()
local path = p.run("R/probe.txt", "hostile")
local spent = os.clock() - cpu
local kb_after = collectgarbage("count")

H.truthy(path, "the report is still written")
H.truthy(visits < 5000, ("the walk visits a bounded number of elements (visited %d)"):format(visits))
H.truthy(spent < 2, ("it ends quickly (%.2f s)"):format(spent))
H.truthy(kb_after - kb_before < 4096, ("memory stays bounded (+%d KB)"):format(math.floor(kb_after - kb_before)))
local text = files[path] or ""
H.truthy(text:find("cut:", 1, true), "the report says what was cut")
H.truthy(text:find("claims 1000000000 entries", 1, true), "it names the array's claimed size")
H.truthy(text:find("EnableAdaptiveTriggers (209): unknown", 1, true), "a cut walk never says listed or NOT listed")
H.truthy(writes_seen_during_walk and writes_seen_during_walk:find("OW2DualSense probe report", 1, true),
  "the report is on disk before the walk starts")

-- The walker on its own: every cap.
do
  local now = 0
  local function arr(n, el) return hostile(n, el or function(i) return i end) end
  visits = 0

  -- entries per array
  local w = pl.new_walk{ max_entries = 10, max_depth = 3, max_nodes = 1000, max_seconds = 5, clock = function() return now end }
  local seen = 0
  w:each(arr(50), 1, "Items", function() seen = seen + 1 end)
  H.eq(seen, 10, "at most max_entries of one array")
  H.truthy(w:cuts()[1] and w:cuts()[1]:find("Items: claims 50 entries, walked 10", 1, true), "the cut is named")
  H.eq(w:complete(), false, "a cut walk is not complete")

  -- an implausible size is not walked at all
  w = pl.new_walk{ max_entries = 10, max_depth = 3, max_nodes = 1000, max_seconds = 5, clock = function() return now end }
  seen = 0
  w:each(arr(10 ^ 9), 1, "Huge", function() seen = seen + 1 end)
  H.truthy(seen <= 10, "a huge array yields at most max_entries")

  -- an unknown size is not walked through ForEach
  w = pl.new_walk{ max_entries = 10, max_depth = 3, max_nodes = 1000, max_seconds = 5, clock = function() return now end }
  local nosize = { ForEach = function(_, cb) for i = 1, LIMIT do visits = visits + 1; cb(i, i) end end }
  visits, seen = 0, 0
  w:each(nosize, 1, "NoSize", function() seen = seen + 1 end)
  H.eq(visits, 0, "an array without a size is never iterated")
  H.truthy(table.concat(w:cuts(), "\n"):find("NoSize: size unknown", 1, true), "and the cut says why")

  -- depth
  w = pl.new_walk{ max_entries = 10, max_depth = 2, max_nodes = 1000, max_seconds = 5, clock = function() return now end }
  seen = 0
  w:each(arr(3), 3, "Deep", function() seen = seen + 1 end)
  H.eq(seen, 0, "nothing past max_depth")
  H.truthy(table.concat(w:cuts(), "\n"):find("Deep: depth 3", 1, true), "depth cut named")

  -- total nodes, across arrays
  w = pl.new_walk{ max_entries = 100, max_depth = 3, max_nodes = 25, max_seconds = 5, clock = function() return now end }
  seen = 0
  for _ = 1, 5 do w:each(arr(10), 1, "Many", function() seen = seen + 1 end) end
  H.eq(seen, 25, "max_nodes is shared by every array in the walk")
  H.truthy(table.concat(w:cuts(), "\n"):find("node cap", 1, true), "node cut named")

  -- wall clock
  w = pl.new_walk{ max_entries = 100, max_depth = 3, max_nodes = 1000, max_seconds = 1, clock = function() return now end }
  seen, now = 0, 0
  w:each(arr(100), 1, "Slow", function() seen = seen + 1; now = now + 0.1 end)
  H.truthy(seen <= 11, ("the walk stops at its time budget (%d)"):format(seen))
  H.truthy(table.concat(w:cuts(), "\n"):find("time cap", 1, true), "time cut named")

  -- ForEach fallback when index access fails: still bounded by the size it claims, and stopped early
  now = 0
  w = pl.new_walk{ max_entries = 5, max_depth = 3, max_nodes = 1000, max_seconds = 5, clock = function() return now end }
  local noindex = { GetArrayNum = function() return 40 end,
    ForEach = function(_, cb) for i = 1, 40 do visits = visits + 1; cb(i, i) end end }
  visits, seen = 0, 0
  w:each(noindex, 1, "NoIndex", function() seen = seen + 1 end)
  H.eq(seen, 5, "the fallback hands over at most max_entries")
  H.truthy(visits <= 40, "and never iterates past the claimed size")

  -- a clean walk is complete and has no cuts
  w = pl.new_walk{ max_entries = 10, max_depth = 3, max_nodes = 1000, max_seconds = 5, clock = function() return now end }
  local got = {}
  w:each(arr(3, function(i) return i * 10 end), 1, "Ok", function(v) got[#got + 1] = v end)
  H.eq(table.concat(got, ","), "10,20,30", "elements arrive in order, unwrapped")
  H.eq(w:complete(), true, "complete")
  H.eq(#w:cuts(), 0, "no cuts")
end

-- A run that raises mid-report still leaves what it wrote, with a note saying it ended early.
do
  files = {}
  local glyphs = { report = function() error("glyph report exploded") end }
  local p2 = probe_mod.new{ game = game_mod.new{ ue = ue, log = L, clock = function() return 0 end }, log = L, ue = ue,
    open = open, clock = function() return 0 end, glyphs = glyphs }
  H.eq(p2.run("R/probe.txt", "raises"), nil, "a failed run returns nil")
  local text2 = files["R/probe.txt"] or ""
  H.truthy(text2:find("OW2DualSense probe report", 1, true), "the partial report survives")
  H.truthy(text2:find("== settings menu", 1, true), "with every section written before the failure")
  H.truthy(text2:find("report ended early: the run failed", 1, true), "and a note that it ended early")
end

H.done("probe_walk")
