-- Validates the user's config.lua against defaults, so a typo there cannot stop the mod.
local M = {}

-- One flag per stage, so a failure in one cannot stop the others; all on by default.
M.DEFAULTS = {
  data = true,      -- (a) read the trigger and light bar data (ow2ds_data.lua) into plain tables and write a data report
  triggers = true,  -- (b) follow the equipped weapon and send trigger lines
  release = true,   -- (c) release the triggers when paused, reloading, holstered or dead
  -- Per-weapon trigger feel (docs/trigger-feel.md): kicks per round, charge ramps, and the fire mode
  -- the DLL's shot kick fires from. On since T43: played three times without a fault.
  trigger_feel = true,
  -- Within trigger_feel: beam weapons (spin beam, slow beam) get one continuous buzz, not a pulse per damage tick.
  beam_continuous = true,
  lightbar = true,  -- (d) light bar default colour and states
  -- (g) release the triggers, pause the audio haptics and hold the light bar steady during conversations
  -- and cutscenes (docs/lua-mod.md, "Pause and conversations"). A new read of the player's animation instances.
  pause = true,
  -- (g) within pause: also read the third-person instance's cinematic flag (a second, separate read path)
  pause_cinematic = true,
  -- (h) release the fire trigger while a weapon with a long enough rechamber cycles its action
  -- (docs/lua-mod.md, "Rechamber"). Polls the weapon every tick while such a weapon is equipped.
  rechamber = true,
  -- (d) within lightbar: show radiation exposure as ZyraniumPoisoning and a med kit dose as MedKit
  -- (docs/lua-mod.md, "Poisoning and the med kit"). Two new reads, each behind its own flag.
  -- (i) light left-trigger resistance while blocking with a melee weapon. Off: the design guide keeps the
  -- left trigger light (T10) and the IC has not asked for this. A new read (docs/lua-mod.md, "Blocking").
  block_feel = false,
  lightbar_poison = true,
  lightbar_medkit = true,
  glyphs = true,    -- (e) the PlayStation icon swap
  -- (f) follow the game's own rumble, adaptive trigger and light bar rows. Off until the IC has
  -- tested it: a new read of a game object (docs/settings-integration.md).
  game_settings = false,
  -- (j) read our own rows in the game's Options menu (the menu pak) and send their values to the DLL.
  -- Off until the one-row pak has been seen in the game: a new read of the settings subsystem's value
  -- maps (docs/settings-integration.md, Level C). "observe" reads and logs what it would send.
  game_menu = false,
  probe = false,
  -- Write every value the mod reads to ow2ds_trace_<n>.txt when it changes (docs/lua-mod.md,
  -- "Recording a session"). No new reads: only what the enabled features already read.
  trace = false,
  -- The key that writes MARK <n> into the trace. F7 and F8 belong to the mod; U and J to the game.
  trace_mark_key = "F6",
  -- Developer command ow2ds_give (docs/lua-mod.md, "Giving items"): adds an item to the player's inventory, which
  -- changes the save. Off: nothing is registered and nothing is looked up.
  dev_give = false,
  probe_path = nil,
  log_level = "info",
  poll_ms = 250,
  default_lightbar = nil,
  -- Seconds after the player controller appears or changes during which nothing below it is read.
  settle_seconds = 5,
  -- LoadAsset of the two data assets from the running game. Off: it has not worked (run 7), and the
  -- data comes from ow2ds_data.lua instead.
  load_assets_in_game = false,
}

M.MARK_KEYS = { F1 = true, F2 = true, F3 = true, F4 = true, F6 = true, F9 = true, F10 = true, F11 = true, F12 = true, NUM_ZERO = true }

M.OBSERVABLE = { pause = true, rechamber = true, lightbar_poison = true, lightbar_medkit = true, game_menu = true }

-- "on", "off" or "observe" for a feature flag's resolved value.
function M.mode(v)
  if v == "observe" then return "observe" end
  return v and "on" or "off"
end

local LEVELS = { debug = true, info = true, warn = true, error = true, off = true }

local function clamp(v, lo, hi) return math.max(lo, math.min(hi, v)) end

function M.resolve(user)
  local s = {}
  for k, v in pairs(M.DEFAULTS) do s[k] = v end
  if type(user) ~= "table" then return s end

  for _, k in ipairs{ "data", "triggers", "release", "trigger_feel", "beam_continuous", "lightbar", "pause", "pause_cinematic", "rechamber", "lightbar_poison", "lightbar_medkit", "block_feel", "glyphs", "game_settings", "game_menu", "probe", "dev_give", "load_assets_in_game", "trace" } do
    if type(user[k]) == "boolean" then s[k] = user[k] end
  end
  -- These can also run every read and only log what they would send, so an unproven read
  -- can be recorded without acting on it.
  for k in pairs(M.OBSERVABLE) do
    if user[k] == "observe" then s[k] = "observe" end
  end
  if type(user.trace_mark_key) == "string" and M.MARK_KEYS[user.trace_mark_key] then s.trace_mark_key = user.trace_mark_key end
  if type(user.probe_path) == "string" and user.probe_path ~= "" then s.probe_path = user.probe_path end
  if LEVELS[user.log_level] then s.log_level = user.log_level end
  if type(user.poll_ms) == "number" and user.poll_ms == user.poll_ms then
    s.poll_ms = clamp(math.floor(user.poll_ms), 50, 5000)
  end
  if type(user.settle_seconds) == "number" and user.settle_seconds == user.settle_seconds then
    s.settle_seconds = clamp(user.settle_seconds, 0, 60)
  end
  local c = user.default_lightbar
  if type(c) == "table" and type(c[1]) == "number" and type(c[2]) == "number" and type(c[3]) == "number" then
    s.default_lightbar = {}
    for i = 1, 3 do s.default_lightbar[i] = clamp(math.floor(c[i] + 0.5), 0, 255) end
  end
  return s
end

return M
