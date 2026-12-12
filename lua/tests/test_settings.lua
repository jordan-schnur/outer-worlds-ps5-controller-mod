package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local settings = require("ow2ds.settings")
local log = require("ow2ds.log")

local d = settings.resolve(nil)
for _, k in ipairs{ "data", "triggers", "release", "lightbar", "glyphs" } do H.eq(d[k], true, k .. " default on") end
H.eq(d.probe, false, "probe default off"); H.eq(d.trigger_feel, true, "trigger feel default on (T43)"); H.eq(d.load_assets_in_game, false, "in-game asset loading default off"); H.eq(d.settle_seconds, 5, "settle default")
H.eq(d.poll_ms, 250, "poll default"); H.eq(d.log_level, "info", "log level default"); H.eq(d.default_lightbar, nil, "no default colour")

local s = settings.resolve{ release = false, poll_ms = 5, log_level = "nope", default_lightbar = { 300, -1, 20.4 }, probe = "yes", junk = 1 }
H.eq(s.release, false, "override"); H.eq(s.triggers, true, "others untouched")
H.eq(s.poll_ms, 50, "poll clamped up"); H.eq(settings.resolve{ poll_ms = 999999 }.poll_ms, 5000, "poll clamped down")
H.eq(s.log_level, "info", "bad level ignored"); H.eq(s.probe, false, "non-boolean ignored")
H.list_eq(s.default_lightbar, { 255, 0, 20 }, "default colour clamped")
H.eq(settings.resolve{ default_lightbar = { 1, 2 } }.default_lightbar, nil, "short colour ignored")
H.eq(settings.resolve("garbage").triggers, true, "non-table config")
H.eq(settings.resolve{ settle_seconds = 999 }.settle_seconds, 60, "settle clamped"); H.eq(settings.resolve{ settle_seconds = -3 }.settle_seconds, 0, "settle clamped at 0"); H.eq(settings.resolve{ load_assets_in_game = true }.load_assets_in_game, true, "flag")

-- T39: four features may run their reads without acting ("observe"); the trace is off by default
H.eq(d.trace, false, "trace default off")
for _, k in ipairs{ "pause", "rechamber", "lightbar_poison", "lightbar_medkit" } do
  H.eq(settings.resolve{ [k] = "observe" }[k], "observe", k .. " accepts observe")
  H.eq(settings.resolve{ [k] = false }[k], false, k .. " still accepts false")
  H.eq(settings.resolve{ [k] = "watch" }[k], d[k], k .. ": another word is ignored")
end
-- T41: the menu rows' reader is off by default, and can observe like the four above
H.eq(d.game_menu, false, "game_menu default off")
H.eq(settings.resolve{ game_menu = true }.game_menu, true, "game_menu on")
H.eq(settings.resolve{ game_menu = "observe" }.game_menu, "observe", "game_menu accepts observe")
H.eq(settings.resolve{ game_menu = "yes" }.game_menu, false, "game_menu: another word is ignored")
H.eq(settings.resolve{ triggers = "observe" }.triggers, true, "observe is only for the features that list it")
H.eq(settings.resolve{ trace = true }.trace, true, "trace on")
H.eq(d.trace_mark_key, "F6", "marker key default"); H.eq(settings.resolve{ trace_mark_key = "F9" }.trace_mark_key, "F9", "another free key")
H.eq(settings.resolve{ trace_mark_key = "F8" }.trace_mark_key, "F6", "the probe's key is refused"); H.eq(settings.resolve{ trace_mark_key = "U" }.trace_mark_key, "F6", "a game key is refused")
H.eq(settings.mode("observe"), "observe", "mode: observe"); H.eq(settings.mode(true), "on", "mode: on"); H.eq(settings.mode(false), "off", "mode: off")

-- the shipped config.lua parses and yields the defaults
local chunk = assert(loadfile((arg[0]:match("^(.*)[/\\]") or ".") .. "/../OW2DualSense/Scripts/config.lua"))
local shipped = settings.resolve(chunk())
for k, v in pairs(settings.DEFAULTS) do H.eq(shipped[k], v, "shipped config matches the default for " .. k) end

local out = {}
local L = log.new{ print = function(m) out[#out + 1] = m end, level = "warn" }
L.info("hidden"); L.warn("shown"); L.error("shown2")
H.eq(#out, 2, "level filter"); H.truthy(out[1]:find("OW2DualSense", 1, true), "prefix")
L.once("warn", "same"); L.once("warn", "same"); L.once("warn", "other")
H.eq(#out, 4, "once dedupes")
H.truthy(pcall(log.new{ print = function() error("x") end, level = "debug" }.info, "m"), "log never raises")
H.truthy(pcall(log.new{ level = "off" }.error, "m"), "no print fn")
H.eq(settings.resolve{ trigger_feel = true }.trigger_feel, true, "trigger feel on"); H.eq(settings.resolve{ trigger_feel = 1 }.trigger_feel, true, "non-boolean ignored: the default stands"); H.eq(settings.resolve{ trigger_feel = false }.trigger_feel, false, "trigger feel off")
H.eq(settings.resolve{}.pause, true, "pause on by default"); H.eq(settings.resolve{}.pause_cinematic, true, "cinematic read on by default")
H.eq(settings.resolve{ pause = false }.pause, false, "pause can be turned off")
H.eq(settings.resolve{}.rechamber, true, "rechamber on by default"); H.eq(settings.resolve{ rechamber = false }.rechamber, false, "rechamber can be turned off")
H.eq(settings.resolve{}.lightbar_poison, true, "poison on"); H.eq(settings.resolve{}.lightbar_medkit, true, "med kit on"); H.eq(settings.resolve{ lightbar_medkit = false }.lightbar_medkit, false, "med kit off")
H.eq(settings.resolve{}.block_feel, false, "block feel off by default"); H.eq(settings.resolve{ block_feel = true }.block_feel, true, "block feel can be turned on")
H.eq(settings.resolve{}.beam_continuous, true, "beam continuous on"); H.eq(settings.resolve{ beam_continuous = false }.beam_continuous, false, "and off")
H.eq(settings.resolve{}.dev_give, false, "dev_give off by default"); H.eq(settings.resolve{ dev_give = true }.dev_give, true, "dev_give can be turned on"); H.eq(settings.resolve{ dev_give = "yes" }.dev_give, false, "non-boolean dev_give ignored")
H.done("settings")
