package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local pipe = require("ow2ds.pipe")

local function fake(opts)
  local f = { opens = 0, written = {}, open_ok = true, write_ok = true, flushes = 0, closed = 0, now = 0 }
  f.open = function(path, mode)
    f.opens = f.opens + 1
    f.path, f.mode = path, mode
    if not f.open_ok then return nil, "no pipe" end
    local h = {}
    function h:write(s) if not f.write_ok then return nil, "broken" end; f.written[#f.written + 1] = s; return h end
    function h:flush() f.flushes = f.flushes + 1; return true end
    function h:close() f.closed = f.closed + 1 end
    function h:setvbuf() return true end
    return h
  end
  f.clock = function() return f.now end
  return f
end

-- lazy: nothing opens until the first send
local f = fake()
local p = pipe.new{ open = f.open, clock = f.clock }
H.eq(f.opens, 0, "lazy open")
H.eq(p:send("trigger left off"), true, "send ok")
H.eq(f.opens, 1, "opened on first send")
H.eq(f.path, "\\\\.\\pipe\\ow2ds", "pipe path")
H.eq(f.mode, "w", "mode")
H.eq(f.written[1], "trigger left off\n", "newline added")
H.eq(f.flushes, 1, "flushed")
p:send("reset")
H.eq(f.opens, 1, "stays open")

-- failed open retries at most once a second
f = fake(); f.open_ok = false
p = pipe.new{ open = f.open, clock = f.clock }
H.eq(p:send("a"), false, "fails when pipe absent")
H.eq(f.opens, 1, "first attempt")
f.now = 0.5; p:send("b"); p:send("c")
H.eq(f.opens, 1, "no retry before 1s")
f.now = 1.0; p:send("d")
H.eq(f.opens, 2, "retry at 1s")
f.now = 1.9; p:send("e")
H.eq(f.opens, 2, "throttle measured from last attempt")
f.open_ok = true; f.now = 2.0
H.eq(p:send("f"), true, "recovers")
H.eq(f.written[#f.written], "f\n", "line written after recovery")

-- failed write closes and retries no more than once a second
f = fake(); p = pipe.new{ open = f.open, clock = f.clock }
p:send("a"); f.write_ok = false; f.now = 5
H.eq(p:send("b"), false, "write failure reported")
H.eq(f.closed, 1, "closed on write failure")
f.write_ok = true; f.now = 5.5
H.eq(p:send("c"), false, "no reopen inside the second")
H.eq(f.opens, 1, "no new open yet")
f.now = 6.0
H.eq(p:send("d"), true, "reopens after a second")
H.eq(f.opens, 2, "reopened")

-- on_connect fires on every successful open
f = fake(); local connects = 0
p = pipe.new{ open = f.open, clock = f.clock, on_connect = function(self) connects = connects + 1; self:send("hello 1") end }
p:send("a")
H.eq(connects, 1, "on_connect once")
H.eq(f.written[1], "hello 1\n", "on_connect writes first")
f.write_ok = false; f.now = 3; p:send("b"); f.write_ok = true; f.now = 4; p:send("c")
H.eq(connects, 2, "on_connect after reconnect")

-- never raises
local function boom() error("kaboom") end
p = pipe.new{ open = boom, clock = f.clock }
local ok = pcall(function() p:send("x"); p:send("y") end)
H.truthy(ok, "open that raises")
f = fake(); p = pipe.new{ open = function() return { write = boom, flush = boom, close = boom } end, clock = f.clock }
ok = pcall(function() p:send("x"); f.now = 9; p:send("y"); p:close() end)
H.truthy(ok, "handle that raises")
p = pipe.new{ open = f.open, clock = boom }
ok = pcall(function() p:send("x") end)
H.truthy(ok, "clock that raises")
p = pipe.new{ open = f.open, clock = f.clock, on_connect = boom }
ok = pcall(function() p:send("x") end)
H.truthy(ok, "on_connect that raises")
ok = pcall(function() p:send(nil); p:send(42) end)
H.truthy(ok, "non-string lines")
H.done("pipe")
