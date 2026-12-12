package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local settings = require("ow2ds.settings")
local log = require("ow2ds.log")

local d = settings.resolve(nil)
H.eq(d.triggers, true, "triggers default on")
H.eq(d.lightbar, true, "lightbar default on")
H.eq(d.glyphs, false, "glyphs default off: nothing is written to the game")
H.eq(d.probe, false, "probe default off")
H.eq(d.poll_ms, 100, "poll default")
H.eq(d.log_level, "info", "log level default")
H.eq(d.default_lightbar, nil, "no default colour")

local s = settings.resolve{ triggers = false, poll_ms = 5, log_level = "nope", default_lightbar = { 300, -1, 20.4 }, lightbar_colour = "bytes", probe = "yes", junk = 1 }
H.eq(s.triggers, false, "override")
H.eq(s.poll_ms, 20, "poll clamped up")
H.eq(settings.resolve{ poll_ms = 999999 }.poll_ms, 5000, "poll clamped down")
H.eq(s.log_level, "info", "bad level ignored")
H.eq(s.probe, false, "non-boolean ignored")
H.eq(s.lightbar_colour, "auto", "bad colour mode ignored")
H.list_eq(s.default_lightbar, { 255, 0, 20 }, "default colour clamped")
H.eq(settings.resolve{ default_lightbar = { 1, 2 } }.default_lightbar, nil, "short colour ignored")
H.eq(settings.resolve("garbage").triggers, true, "non-table config")

local out = {}
local L = log.new{ print = function(m) out[#out + 1] = m end, level = "warn" }
L.info("hidden"); L.warn("shown"); L.error("shown2")
H.eq(#out, 2, "level filter")
H.truthy(out[1]:find("OW2DualSense", 1, true), "prefix")
L.once("warn", "same"); L.once("warn", "same"); L.once("warn", "other")
H.eq(#out, 4, "once dedupes")
local bad = log.new{ print = function() error("x") end, level = "debug" }
H.truthy(pcall(bad.info, "m"), "log never raises")
H.truthy(pcall(log.new{ level = "off" }.error, "m"), "no print fn")
H.done("settings")
