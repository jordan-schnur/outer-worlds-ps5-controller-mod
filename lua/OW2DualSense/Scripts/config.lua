-- Edit this file. Anything missing or invalid falls back to the default.
-- Each stage has its own flag and starts a few seconds after the one before, so the logs and
-- ow2ds_breadcrumb.txt show how far a run got. A step that killed the game is disabled on the next
-- start (ow2ds_denylist.txt beside the reports; delete it to re-enable).
-- pause, rechamber, lightbar_poison, lightbar_medkit and game_menu also take "observe": every read runs (and goes
-- into the trace), and the log says what would have been sent, but nothing is sent.
return {
  data = true,        -- (a) read the trigger and light bar data from ow2ds_data.lua (beside this file) and write ow2ds_data_<n>.txt
  triggers = true,    -- (b) adaptive triggers: follow the equipped weapon
  release = true,     -- (c) release the triggers when paused, reloading, holstered or dead
  trigger_feel = false, -- (b) also: weapons feel different by how they fire (a kick per round on automatics, a ramp on charge weapons); needs triggers
  beam_continuous = true, -- (b) within trigger_feel: the beam weapons (spin beam, slow beam) buzz continuously instead of pulsing per damage tick
  lightbar = true,    -- (d) light bar default colour and states
  block_feel = false, -- (i) light left-trigger resistance while blocking with a melee weapon (untested; the design guide keeps the left trigger light)
  lightbar_poison = true, -- (d) within lightbar: radiation exposure shows the zyranium poisoning state (a guess that they are the same quantity)
  lightbar_medkit = true, -- (d) within lightbar: a med kit dose shows the med kit state for a few seconds
  pause = true,       -- (g) conversations and cutscenes: release the triggers, pause the audio haptics, hold the light bar steady
  pause_cinematic = true, -- (g) within pause: also follow the cutscene flag on the third-person animation instance
  rechamber = true,   -- (h) release the fire trigger while a slow-cycling weapon (the tactical rifle, the snipers) rechambers after a shot
  glyphs = true,      -- (e) PlayStation button prompts: swaps the game's Xbox icon data for its Sony data, F7 restores
  game_settings = false, -- (f) follow the game's own Rumble, Adaptive Triggers and Light Bar rows once you change one (untested; see docs/settings-integration.md)
  game_menu = false, -- (j) send the DualSense rows of the game's Options menu (the menu pak) to the controller (untested; see docs/settings-integration.md)
  trace = false,      -- record every value the mod reads, when it changes, to ow2ds_trace_<n>.txt beside the reports (docs/lua-mod.md, "Recording a session")
  trace_mark_key = "F6", -- with trace on: writes MARK <n> into the trace, to stamp a moment (F1-F4, F6, F9-F12 or NUM_ZERO)
  probe = false,      -- write numbered reports of what the game exposes: F8, or 20 s after the player appears
  -- probe_path = "C:\\Users\\you\\Desktop\\ow2ds_probe.txt",  -- first report; later ones get _2, _3 ...; default: next to the mod

  dev_give = false,   -- developer console command ow2ds_give <name> [count]: adds a test item to your inventory. CHANGES THE SAVE: use a separate save (docs/lua-mod.md, "Giving items")

  log_level = "info", -- debug | info | warn | error | off
  poll_ms = 250,      -- how often the game is read, 50-5000

  settle_seconds = 5, -- after the player controller appears or changes (a level load), read nothing for this long and release the triggers
  load_assets_in_game = false, -- also try LoadAsset on the two data assets when ow2ds_data.lua is missing (has not worked; leave off)

  -- default_lightbar = { 0, 80, 255 },  -- 0-255 each; overrides the game's own default colour when no state is showing
}
