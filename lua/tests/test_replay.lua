package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local replay = require("replay")

-- An invented recording in the trace format (never a real one: a recording is game data).
local function rec(rows)
  local out = { "# ow2ds trace 1\twall\tseconds\tkind\tfields" }
  for _, r in ipairs(rows) do out[#out + 1] = table.concat(r, "\t") end
  return table.concat(out, "\n") .. "\n"
end
local function V(t, id, member, old, new) return { ("12:00:%06.3f"):format(t), ("%.3f"):format(t), "V", id, member, old, new } end
local function has(out, s) for _, l in ipairs(out) do if l:find(s, 1, true) then return true end end return false end
local function index(out, s) for i, l in ipairs(out) do if l:find(s, 1, true) then return i end end return nil end

local text = rec{
  V(1, "weapon.id", "GetFullName", "-", "Weapon_MR_Tactical_C /w"),
  V(1, "pause.conv", "bIsInConversation", "-", "false"),
  V(1, "pause.pconv", "bIsInPlayerConversation", "-", "false"),
  { "12:00:02.000", "2.000", "MARK", "1" },
  V(2.5, "pause.conv", "bIsInConversation", "false", "true"),
  V(3, "pause.pconv", "bIsInPlayerConversation", "false", "true"),
  V(5, "pause.pconv", "bIsInPlayerConversation", "true", "false"),
  V(6, "lightbar.toxicity", "GetCurrentToxicity", "-", "10"),
  V(7, "lightbar.toxicity", "GetCurrentToxicity", "10", "30"),
  V(8, "rechamber.state", "IsRechambering", "-", "true"),
  V(8.5, "rechamber.state", "IsRechambering", "true", "false"),
  { "12:00:09.000", "9.000", "WOULD", "observe", "would send: trigger right off" },
  V(9.8, "lightbar.rad", "GetNormalizedRadToxicity", "-", "0.5"),
}
local out = replay.run(text)
H.truthy(has(out, "12:00:01.000 send trigger right weapon 4 6 6"), "a weapon in the recording arms the stand-in trigger")
H.truthy(has(out, "12:00:02.000 MARK 1"), "marks are shown in place")
H.eq(index(out, "12:00:02.500 send trigger right off"), nil, "bIsInConversation alone does not pause, as in the mod")
H.truthy(has(out, "12:00:03.000 hold starts: pause"), "the player conversation does")
H.truthy(has(out, "12:00:03.000 send haptics pause"), "and pauses the haptics")
H.truthy(has(out, "12:00:05.000 hold ends: pause"), "its end")
H.truthy(has(out, "12:00:07.000 send lightbar"), "a toxicity rise shows the med kit state")
H.truthy(has(out, "12:00:08.000 hold starts: rechamber"), "a rechamber starts")
H.truthy(has(out, "12:00:08.500 send trigger right weapon 4 6 6"), "and ends")
H.truthy(has(out, "12:00:09.000 recorded: would send: trigger right off"), "what observe logged in the game is shown beside the replay")
H.truthy(has(out, "12:00:09.800 light bar state enters: ZyraniumPoisoning"), "radiation shows poisoning")
H.truthy(has(out, "lightbar reset") or has(out, "light bar state leaves: MedKit"), "the med kit state ends after its hold")
H.truthy(out[1]:find("stand-in", 1, true), "the first line says the weapon and colours are stand-ins")

-- the player gone, or the flags unreadable, lets the pause go as live does
local gone = rec{ V(1, "weapon.id", "GetFullName", "-", "W /w"), V(2, "pause.pconv", "bIsInPlayerConversation", "-", "true"),
  V(3, "pause.fpvanim", "AnimScriptInstance", "X /x", "nil (null)") }
H.truthy(has(replay.run(gone), "12:00:03.000 hold ends: pause"), "unreadable flags end the pause")
local dead = rec{ V(1, "weapon.id", "GetFullName", "-", "W /w"), V(2, "pause.pconv", "bIsInPlayerConversation", "-", "true"),
  V(3, "player.pawn", "Pawn", "P /p", "nil (null)") }
H.truthy(has(replay.run(dead), "12:00:03.000 hold ends: pause"), "no player ends the pause")

-- the cinematic flag counts only with --cinematic, as pause_cinematic in the mod
local cine = rec{ V(1, "weapon.id", "GetFullName", "-", "W /w"), V(2, "pause.cine", "bIsInCinematicMode", "-", "true") }
H.eq(has(replay.run(cine), "hold starts: pause"), false, "cinematic ignored by default")
H.truthy(has(replay.run(cine, { cinematic = true }), "hold starts: pause"), "and counted with cinematic")

-- the command line: a path, and nothing else is read
local path = os.tmpname()
local f = assert(io.open(path, "w")); f:write(text); f:close()
local lines, code = replay.main({ path })
os.remove(path)
H.eq(code, 0, "the command line runs on a file")
H.truthy(#lines > 5, "and prints the replay")
local _, bad = replay.main({})
H.eq(bad, 2, "no path: usage")
H.done("replay")
