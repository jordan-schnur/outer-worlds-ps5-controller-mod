-- Edit this file. Anything missing or invalid falls back to the default.
-- Each stage has its own flag and starts a few seconds after the one before, so the logs and
-- ow2ds_breadcrumb.txt show how far a run got. A step that killed the game is disabled on the next
-- start (ow2ds_denylist.txt beside the reports; delete it to re-enable).
return {
  data = true,        -- (a) load the trigger and light bar data and write ow2ds_data_<n>.txt
  triggers = true,    -- (b) adaptive triggers: follow the equipped weapon
  release = true,     -- (c) release the triggers when paused, reloading, holstered or dead
  lightbar = true,    -- (d) light bar default colour and states
  glyphs = true,      -- (e) PlayStation button prompts: swaps the game's Xbox icon data for its Sony data, F7 restores
  probe = false,      -- write numbered reports of what the game exposes: F8, or 20 s after leaving the main menu
  -- probe_path = "C:\\Users\\you\\Desktop\\ow2ds_probe.txt",  -- first report; later ones get _2, _3 ...; default: next to the mod

  log_level = "info", -- debug | info | warn | error | off
  poll_ms = 250,      -- how often the game is read, 50-5000

  -- default_lightbar = { 0, 80, 255 },  -- 0-255 each; overrides the game's own default colour when no state is showing
}
