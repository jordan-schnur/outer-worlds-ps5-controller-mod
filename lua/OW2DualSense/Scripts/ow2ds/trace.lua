-- The signal trace (docs/lua-mod.md, "Recording a session"): every value the mod reads, written
-- when it changes, so later logic can be built against a recording instead of a guess. Pure: the
-- file, the clocks and the value texts are passed in; game.lua describes the values.
--
-- One tab-separated line per event: wall time, monotonic seconds, kind, then the kind's fields.
--   V      step id, member, old value ("-" the first time), new value
--   MARK   number (the player pressed the marker key)
--   WOULD  feature, the line an observed feature would have sent
--   DROPPED count, why (written when the per-second cap lets lines through again)
--   STOP   why (the size cap; nothing follows)
local M = {}
local Trace = {}
Trace.__index = Trace

M.HEADER = "# ow2ds trace 1\twall\tseconds\tkind\tfields"
M.MAX_PER_SECOND = 200
M.MAX_BYTES = 8 * 1024 * 1024

local function clean(s) return (tostring(s):gsub("[\t\r\n]", " ")) end

-- A function from the monotonic clock to "HH:MM:SS.mmm": the wall second at start, plus the time
-- since. os.time has whole seconds only, so the milliseconds are relative to the start.
function M.wall_clock(time, now, date)
  time, date = time or os.time, date or os.date
  local t0, c0 = time(), now()
  return function(c)
    local ms = math.floor(((c or now()) - c0) * 1000 + 0.5)
    if ms < 0 then ms = 0 end
    return ("%s.%03d"):format(date("%H:%M:%S", t0 + math.floor(ms / 1000)), ms % 1000)
  end
end

-- opts: open (io.open), path, now (monotonic seconds), wall (seconds -> text), max_per_second, max_bytes
function M.new(opts)
  local self = setmetatable({ on = false, last = {}, marks = 0, bytes = 0, dropped = 0 }, Trace)
  self.now, self.wall = opts.now, opts.wall
  self.max_per_second = opts.max_per_second or M.MAX_PER_SECOND
  self.max_bytes = opts.max_bytes or M.MAX_BYTES
  self.window, self.used = nil, 0
  local ok, f = pcall(opts.open, opts.path, "w")
  if not ok or not f then return self end
  self.file = f
  -- Line buffered, so a crash loses at most the line being written.
  pcall(f.setvbuf, f, "line")
  self.on = true
  self:_put(M.HEADER .. "\n")
  return self
end

function Trace:_off()
  self.on = false
  if self.file then pcall(self.file.close, self.file) end
  self.file = nil
end

-- Writes raw text; false (and the trace off) on any failure.
function Trace:_put(text)
  if not self.on then return false end
  local ok, res = pcall(self.file.write, self.file, text)
  if not ok or not res then self:_off(); return false end
  self.bytes = self.bytes + #text
  return true
end

-- One event line, within the size cap. `capped`: counts against the per-second cap.
function Trace:_line(kind, fields, capped)
  if not self.on then return false end
  local t = self.now()
  if capped then
    local w = math.floor(t)
    if w ~= self.window then
      self.window, self.used = w, 0
      if self.dropped > 0 then
        local n = self.dropped
        self.dropped = 0
        self:_line("DROPPED", { n, ("more than %d lines a second"):format(self.max_per_second) }, false)
      end
    end
    if self.used >= self.max_per_second then self.dropped = self.dropped + 1; return false end
    self.used = self.used + 1
  end
  local parts = { self.wall(t), ("%.3f"):format(t), kind }
  for _, v in ipairs(fields) do parts[#parts + 1] = clean(v) end
  local text = table.concat(parts, "\t") .. "\n"
  if self.bytes + #text > self.max_bytes then
    self:_put(table.concat({ self.wall(t), ("%.3f"):format(t), "STOP", ("size cap of %d bytes reached"):format(self.max_bytes) }, "\t") .. "\n")
    self:_off()
    return false
  end
  return self:_put(text)
end

-- A value read at step `id` from `member`; written only when it differs from the last one written.
function Trace:value(id, member, text)
  if not self.on then return end
  local key = tostring(id) .. "\0" .. tostring(member)
  local old = self.last[key]
  if old == text then return end
  -- A dropped change is not remembered, so it is written the next time it is read.
  if self:_line("V", { id, member, old == nil and "-" or old, text }, true) then self.last[key] = text end
end

-- Returns the mark's number, or nil when the trace is off.
function Trace:mark()
  if not self.on then return nil end
  self.marks = self.marks + 1
  self:_line("MARK", { self.marks }, false)
  return self.marks
end

function Trace:note(kind, ...)
  self:_line(kind, { ... }, false)
end

function Trace:close() self:_off() end

return M
