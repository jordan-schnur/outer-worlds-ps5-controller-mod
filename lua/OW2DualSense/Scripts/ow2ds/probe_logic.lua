-- Pure helpers for the probe and its siblings: report paths, size and time caps, the auto-run timer.
local M = {}

-- Never overwrite an earlier report: base, base_2, base_3 ... (the number goes before the extension).
function M.next_path(base, exists)
  if not exists(base) then return base end
  local stem, ext = base:match("^(.*)(%.[^./\\]*)$")
  if not stem then stem, ext = base, "" end
  local i = 2
  while exists(stem .. "_" .. i .. ext) do i = i + 1 end
  return stem .. "_" .. i .. ext
end

-- stem_1 .. stem_N ext: the first number whose file does not exist yet.
function M.numbered_path(stem, ext, exists)
  local i = 1
  while exists(stem .. "_" .. i .. ext) do i = i + 1 end
  return stem .. "_" .. i .. ext
end

-- A bounded walk over UE4SS arrays. It never trusts TArray:ForEach to stop when the callback returns
-- true: UE4SS does not document that, and the F8 hang of 2026-12-12 (breadcrumb
-- probe.settings.rows.walk, 14.6 GB, game thread stopped) is what an unstoppable ForEach over an
-- array with a wrong size looks like. So the size is read first, an array with no size or a size
-- past max_claimed is not walked, elements are fetched by index up to max_entries, and every element
-- counts against one node cap and one wall-clock deadline shared by the whole walk. Each cut is
-- recorded so the report can say what it did not see. A single native call that blocks cannot be
-- interrupted from Lua; these caps bound the number of calls, not the length of one.
local STOP = setmetatable({}, { __tostring = function() return "probe walk stop" end })

function M.new_walk(opts)
  local clock = opts.clock or os.clock
  local deadline = clock() + opts.max_seconds
  local max_claimed = opts.max_claimed or 100000
  local w = { nodes = 0, list = {}, halted = nil }

  local function cut(text) w.list[#w.list + 1] = text end

  -- Shared caps: once one trips, every later array is skipped without touching it.
  function w:halt()
    if self.halted then return true end
    if self.nodes >= opts.max_nodes then self.halted = ("node cap (%d elements in all)"):format(opts.max_nodes)
    elseif clock() > deadline then self.halted = ("time cap (%g s)"):format(opts.max_seconds) end
    if self.halted then cut(self.halted .. " reached: the rest was not walked") end
    return self.halted ~= nil
  end

  local function unwrap(e)
    if type(e) == "table" or type(e) == "userdata" then
      local ok, v = pcall(function() return e:get() end)
      if ok and v ~= nil then return v end
    end
    return e
  end

  -- fn(element) for each element of arr; label names the array in cuts. Returns true when every
  -- element was handed over.
  function w:each(arr, depth, label, fn)
    if depth > opts.max_depth then cut(("%s: depth %d is past the cap of %d, not walked"):format(label, depth, opts.max_depth)); return false end
    if self:halt() then return false end
    local ok, n = pcall(function() return arr:GetArrayNum() end)
    n = ok and tonumber(n) or nil
    if n == nil or n < 0 or n ~= math.floor(n) then cut(label .. ": size unknown, not walked"); return false end
    if n > max_claimed then cut(("%s: claims %d entries, more than %d is not plausible, not walked"):format(label, n, max_claimed)); return false end
    local take = math.min(n, opts.max_entries)
    if take < n then cut(("%s: claims %d entries, walked %d"):format(label, n, take)) end
    local done = 0
    local function visit(e)
      if done >= take or self:halt() then return false end
      done, self.nodes = done + 1, self.nodes + 1
      fn(unwrap(e))
      return true
    end
    -- Index access first; the loop is ours, so it ends.
    local iok, first = pcall(function() return arr[1] end)
    if take > 0 and iok and first ~= nil then
      if visit(first) then
        for i = 2, take do
          local gok, e = pcall(function() return arr[i] end)
          if not gok or e == nil then cut(("%s: element %d not readable, stopped"):format(label, i)); break end
          if not visit(e) then break end
        end
      end
    elseif take > 0 then
      -- No index access: ForEach over an array whose size is known and plausible, stopped by raising
      -- (and by returning true), so even a ForEach that ignores both visits at most n elements.
      pcall(function()
        arr:ForEach(function(_, e)
          if not visit(e) then error(STOP) end
        end)
      end)
    end
    return done == n
  end

  function w:cuts() return self.list end
  function w:complete() return #self.list == 0 end
  return w
end

-- Collects report lines under a byte cap and a wall-clock cap. With opts.sink, each line goes to the
-- sink as it is added (so a report survives a run that never finishes) instead of being kept.
function M.new_budget(opts)
  local b = { bytes = 0, lines = {}, why = nil }
  local clock = opts.clock or os.clock
  local start = clock()

  function b:exhausted()
    if self.why then return true end
    if clock() - start > opts.max_seconds then self.why = "time cap" end
    return self.why ~= nil
  end

  function b:remaining() return math.max(0, opts.max_seconds - (clock() - start)) end

  function b:add(line)
    if self:exhausted() then return false end
    if self.bytes + #line + 1 > opts.max_bytes then self.why = "size cap"; return false end
    self.bytes = self.bytes + #line + 1
    if opts.sink then opts.sink(line) else self.lines[#self.lines + 1] = line end
    return true
  end

  -- The closing note, for a sink: what text() would append.
  function b:footer()
    return self.why and ("-- report truncated: " .. self.why .. " reached (time or size)") or nil
  end

  function b:text()
    local t = table.concat(self.lines, "\n") .. "\n"
    if self.why then t = t .. "-- report truncated: " .. self.why .. " reached (time or size)\n" end
    return t
  end
  return b
end

-- Fires once, `delay` seconds after the controller's class name stops containing the menu word.
function M.new_menu_watch(opts)
  local w = { fired = false, since = nil }
  function w:observe(now, class_name)
    if type(class_name) ~= "string" or self.fired then return false end
    if class_name:lower():find(opts.menu_word:lower(), 1, true) then
      self.since = nil
      return false
    end
    self.since = self.since or now
    if now - self.since >= opts.delay then
      self.fired = true
      return true
    end
    return false
  end
  return w
end

return M
