-- Crash attribution. An access violation inside UE4SS cannot be caught by pcall, so before every
-- kind of object access the mod writes a short step id to a file, and clears it after the group
-- of steps returns. If the next start finds the file not "idle", that step killed the game: it is
-- logged, and added to a persisted denylist so the same access is never made again.
-- IO is injected so the logic is testable. The file is kept open and rewritten in place (seek,
-- write, flush): no new file or directory entry per step and no fsync.
local M = {}
local Crumb = {}
Crumb.__index = Crumb

M.WIDTH = 200
M.BREADCRUMB = "ow2ds_breadcrumb.txt"
M.DENYLIST = "ow2ds_denylist.txt"

local function read_all(open, path)
  local f = open(path, "r")
  if not f then return nil end
  local ok, text = pcall(f.read, f, "a")
  pcall(f.close, f)
  return ok and text or nil
end

-- opts: open (io.open), dir (with trailing separator), log (the log object)
function M.new(opts)
  local self = setmetatable({}, Crumb)
  self.open = opts.open or io.open
  self.log = opts.log
  self.crumb_path = opts.dir .. M.BREADCRUMB
  self.deny_path = opts.dir .. M.DENYLIST
  self.denied_ids = {}
  self.died = nil
  self.file = nil
  self.writes = 0
  return self
end

function Crumb:_save_denylist()
  local ids = {}
  for id in pairs(self.denied_ids) do ids[#ids + 1] = id end
  table.sort(ids)
  local f = self.open(self.deny_path, "w")
  if not f then return end
  pcall(f.write, f, table.concat(ids, "\n") .. (#ids > 0 and "\n" or ""))
  pcall(f.close, f)
end

function Crumb:_write(text)
  if not self.file then
    self.file = self.open(self.crumb_path, "w")
    if not self.file then return false end
  end
  local f = self.file
  text = text:sub(1, M.WIDTH)
  local pad = text .. string.rep(" ", M.WIDTH - #text)
  pcall(f.seek, f, "set", 0)
  local ok = pcall(f.write, f, pad)
  pcall(f.flush, f)
  self.writes = self.writes + 1
  return ok
end

-- Reads the previous run's crumb and denylist. Returns the step the previous run died in, or nil.
function Crumb:start()
  local deny = read_all(self.open, self.deny_path)
  if deny then
    for line in deny:gmatch("[^\r\n]+") do
      local id = line:match("^%s*(.-)%s*$")
      if id ~= "" then self.denied_ids[id] = true end
    end
  end
  local prev = read_all(self.open, self.crumb_path)
  if prev then
    prev = prev:gsub("%z", ""):match("^%s*(.-)%s*$")
    if prev ~= "" and prev ~= "idle" then
      local id, detail = prev:match("^([^|]*)|?(.*)$")
      self.died = { id = id, detail = detail, raw = prev }
      self.denied_ids[id] = true
      self:_save_denylist()
      self.log.error(("previous run died during: %s (step %s). That step is disabled for this run and from now on; delete %s to re-enable it."):format(prev, id, self.deny_path))
    end
  end
  self:_write("idle")
  return self.died
end

function Crumb:denied(id) return self.denied_ids[id] == true end

-- Marks the start of one access. Returns false, without writing, when the step is on the denylist.
function Crumb:enter(id, detail)
  if self.denied_ids[id] then return false end
  self:_write(id .. "|" .. (detail or ""))
  return true
end

-- Marks the end of a group of accesses.
function Crumb:idle() self:_write("idle") end

-- Runs fn as one step: skipped when denied, crumb written before, and fn's result returned.
-- A Lua error is caught and logged once; it is not a crash and does not deny the step.
function Crumb:step(id, detail, fn)
  if not self:enter(id, detail) then return nil, "denied" end
  local ok, res = pcall(fn)
  if not ok then self.log.once("warn", id .. ": " .. tostring(res)); return nil, "error" end
  return res
end

return M
