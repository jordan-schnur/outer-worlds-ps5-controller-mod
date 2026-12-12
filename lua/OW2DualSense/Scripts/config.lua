-- Edit this file. Anything missing or invalid falls back to the default.
return {
  triggers = true,    -- adaptive triggers
  lightbar = true,    -- light bar states
  glyphs = true,      -- PlayStation button prompts: swaps the game's Xbox icon data for its Sony data, F7 restores (see docs/lua-mod.md)
  probe = false,      -- write numbered reports of what the game exposes: F8, or 20 s after leaving the main menu
  -- probe_path = "C:\\Users\\you\\Desktop\\ow2ds_probe.txt",  -- first report; later ones get _2, _3 ...; default: next to the mod

  log_level = "info", -- debug | info | warn | error | off
  poll_ms = 100,      -- how often the game is read, 20-5000

  -- default_lightbar = { 0, 80, 255 },  -- 0-255 each; used when no game state is showing
  lightbar_colour = "auto", -- how to read the game's colours: auto | float (0-1) | byte (0-255)
  -- low_health = 0.25,  -- the mod's own idea, not the game's: pulse red below this health fraction (0-1]
}
