package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local trace = require("ow2ds.trace")

-- A file that keeps what was written; `fail_after` makes the n-th write fail.
local function fake_open(store, fail_after)
  local writes = 0
  return function(path, mode)
    store.path, store.mode, store.text, store.closed = path, mode, "", false
    return {
      write = function(_, s)
        writes = writes + 1
        if fail_after and writes > fail_after then return nil, "disk full" end
        store.text = store.text .. s
        return true
      end,
      flush = function() return true end,
      setvbuf = function() return true end,
      close = function() store.closed = true; return true end,
    }
  end
end
local function lines(store) local t = {}; for l in store.text:gmatch("[^\n]+") do t[#t + 1] = l end; return t end

-- change-only values, with wall time, monotonic seconds, step id, member, old and new
do
  local st, now = {}, 10
  local T = trace.new{ open = fake_open(st), path = "x/ow2ds_trace_1.txt", now = function() return now end, wall = function() return "13:05:39.250" end }
  H.eq(st.mode, "w", "the file is opened once for writing")
  T:value("pause.conv", "bIsInConversation", "false")
  T:value("pause.conv", "bIsInConversation", "false")
  now = 10.25
  T:value("pause.conv", "bIsInConversation", "true")
  T:value("pause.pconv", "bIsInPlayerConversation", "false")
  local l = lines(st)
  H.eq(#l, 4, "header and three changes")
  H.truthy(l[1]:find("^# ow2ds trace 1"), "header names the format")
  H.eq(l[2], "13:05:39.250\t10.000\tV\tpause.conv\tbIsInConversation\t-\tfalse", "first value: old is -")
  H.eq(l[3], "13:05:39.250\t10.250\tV\tpause.conv\tbIsInConversation\tfalse\ttrue", "a change")
  H.eq(l[4], "13:05:39.250\t10.250\tV\tpause.pconv\tbIsInPlayerConversation\t-\tfalse", "another member")
  H.eq(T:mark(), 1, "first mark is 1"); H.eq(T:mark(), 2, "then 2")
  T:note("WOULD", "pause", "trigger right off")
  l = lines(st)
  H.eq(l[5], "13:05:39.250\t10.250\tMARK\t1", "mark line")
  H.eq(l[7], "13:05:39.250\t10.250\tWOULD\tpause\ttrigger right off", "note line")
  T:value("x", "m\tn", "a\nb")
  H.eq(lines(st)[8], "13:05:39.250\t10.250\tV\tx\tm n\t-\ta b", "tabs and newlines in fields become spaces")
end

-- per-second cap: the rest is dropped, counted, and a dropped change is written once allowed again
do
  local st, now = {}, 0
  local T = trace.new{ open = fake_open(st), path = "p", now = function() return now end, wall = function() return "w" end, max_per_second = 3 }
  for i = 1, 5 do T:value("s" .. i, "m", "1") end
  H.eq(#lines(st), 4, "header and three values in the first second")
  now = 1.1
  T:value("s4", "m", "1")
  local l = lines(st)
  H.eq(l[5], "w\t1.100\tDROPPED\t2\tmore than 3 lines a second", "the next second says what was dropped")
  H.eq(l[6], "w\t1.100\tV\ts4\tm\t-\t1", "a dropped value is written when it is read again")
end

-- size cap: a STOP line, then nothing
do
  local st = {}
  local T = trace.new{ open = fake_open(st), path = "p", now = function() return 0 end, wall = function() return "w" end, max_bytes = 120, max_per_second = 1000 }
  for i = 1, 20 do T:value("step" .. i, "member", "value") end
  local l = lines(st)
  H.truthy(l[#l]:find("\tSTOP\tsize cap of 120 bytes reached", 1, true), "the last line says why it stopped")
  H.eq(T.on, false, "and the trace is off")
  local n = #st.text
  T:value("late", "m", "1"); T:mark()
  H.eq(#st.text, n, "nothing after the stop")
  H.eq(st.closed, true, "the file is closed")
end

-- a write failure turns the trace off quietly; a file that cannot be opened leaves it off
do
  local st = {}
  local T = trace.new{ open = fake_open(st, 2), path = "p", now = function() return 0 end, wall = function() return "w" end }
  T:value("a", "m", "1")
  H.eq(T.on, true, "still on after a good write")
  T:value("b", "m", "1")
  H.eq(T.on, false, "off after a failed write")
  T:value("c", "m", "1")
  H.eq(st.closed, true, "closed")
  local U = trace.new{ open = function() return nil, "denied" end, path = "p", now = function() return 0 end, wall = function() return "w" end }
  H.eq(U.on, false, "cannot open: off")
  U:value("a", "m", "1"); H.eq(U:mark(), nil, "a mark on a trace that is off does nothing")
  local V = trace.new{ open = function() error("boom") end, path = "p", now = function() return 0 end, wall = function() return "w" end }
  H.eq(V.on, false, "an open that throws: off")
end

-- the wall clock with milliseconds, from os.time at start plus the monotonic clock since
do
  local w = trace.wall_clock(function() return 3600 * 13 + 60 * 5 + 39 end, function() return 100 end,
    function(fmt, t) return ("%02d:%02d:%02d"):format(t // 3600 % 24, t // 60 % 60, t % 60) end)
  H.eq(w(100.25), "13:05:39.250", "start time plus 0.25 s")
  H.eq(w(101.999), "13:05:40.999", "milliseconds carry into seconds")
end
H.done("trace")
