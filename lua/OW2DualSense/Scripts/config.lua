-- Edit this file. Anything missing or invalid falls back to the default.
return {
  triggers = true,    -- adaptive triggers
  lightbar = true,    -- light bar states
  glyphs = true,      -- switch button prompts to PlayStation glyphs through the engine's own CommonInput switch, with a read-back (unverified in game; see docs/lua-mod.md)
  probe = false,      -- write a report of what the game exposes, then see docs/lua-mod.md
  -- probe_path = "C:\\Users\\you\\Desktop\\ow2ds_probe.txt",  -- default: next to the mod

  log_level = "info", -- debug | info | warn | error | off
  poll_ms = 100,      -- how often the game is read, 20-5000

  -- default_lightbar = { 0, 80, 255 },  -- 0-255 each; used when no game state is showing
  lightbar_colour = "auto", -- how to read the game's colours: auto | float (0-1) | byte (0-255)
  -- low_health = 0.25,  -- the mod's own idea, not the game's: pulse red below this health fraction (0-1]
}
