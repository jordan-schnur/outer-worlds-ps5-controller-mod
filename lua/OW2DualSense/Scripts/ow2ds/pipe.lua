-- Client end of \\.\pipe\ow2ds. Opens lazily and never raises: the game must not
-- notice whether the DLL is there.
local M = {}
local Pipe = {}
Pipe.__index = Pipe

M.PATH = "\\\\.\\pipe\\ow2ds"
M.RETRY_SECONDS = 1

-- opts: open (io.open), clock (seconds, monotonic), on_connect(self), path, log(msg)
function M.new(opts)
  local self = setmetatable({}, Pipe)
  self.open = opts.open or io.open
  self.clock = opts.clock or os.clock
  self.on_connect = opts.on_connect
  self.path = opts.path or M.PATH
  self.log = opts.log or function() end
  self.handle = nil
  self.last_attempt = nil
  return self
end

function Pipe:_now()
  local ok, t = pcall(self.clock)
  if ok and type(t) == "number" then return t end
  return nil
end

function Pipe:close()
  local h = self.handle
  self.handle = nil
  if h then pcall(h.close, h) end
end

-- Returns true when connected.
function Pipe:_ensure()
  if self.handle then return true end
  local now = self:_now()
  -- Without a usable clock, never retry: spinning on a dead pipe would cost more than silence.
  if not now then return false end
  if self.last_attempt and now - self.last_attempt < M.RETRY_SECONDS then return false end
  self.last_attempt = now
  local ok, h, err = pcall(self.open, self.path, "w")
  if not ok or not h then
    self.log("pipe open failed: " .. tostring(ok and err or h))
    return false
  end
  pcall(h.setvbuf, h, "no")
  self.handle = h
  if self.on_connect then
    local cok, cerr = pcall(self.on_connect, self)
    if not cok then self.log("pipe on_connect failed: " .. tostring(cerr)) end
  end
  return self.handle ~= nil
end

function Pipe:send(line)
  if type(line) ~= "string" then return false end
  if not self:_ensure() then return false end
  local h = self.handle
  local ok, r = pcall(function()
    local w, werr = h:write(line .. "\n")
    if not w then error(werr or "write failed", 0) end
    h:flush()
  end)
  if not ok then
    self.log("pipe write failed: " .. tostring(r))
    self:close()
    -- The failure counts as an attempt so the retry throttle starts now.
    self.last_attempt = self:_now() or self.last_attempt
    return false
  end
  return true
end

return M
