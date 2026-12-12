-- Pure helpers for the probe: what to match, where to write, when to stop, when to auto-run.
local M = {}

-- Words from the ticket; case-insensitive plain substrings.
M.GAMEPLAY_WORDS = { "weapon", "equip", "holster", "reload", "ammo", "health", "death", "dead", "gadget", "inventory", "hazard" }
M.INPUT_WORDS = { "gamepad", "controller", "icon", "glyph", "hotkey", "input" }
M.ASSET_WORDS = { "SonyControllerIcons", "XboxOneControllerIcons", "GamepadGlyphSet", "GamepadSelector", "ControllerMappings" }

function M.name_matches(name, words)
  if type(name) ~= "string" then return false end
  local n = name:lower()
  for _, w in ipairs(words) do
    if n:find(w:lower(), 1, true) then return true end
  end
  return false
end

-- Never overwrite an earlier report: base, base_2, base_3 ... (the number goes before the extension).
function M.next_path(base, exists)
  if not exists(base) then return base end
  local stem, ext = base:match("^(.*)(%.[^./\\]*)$")
  if not stem then stem, ext = base, "" end
  local i = 2
  while exists(stem .. "_" .. i .. ext) do i = i + 1 end
  return stem .. "_" .. i .. ext
end

-- stem_1 .. stem_N ext: the first number whose file does not exist yet.
function M.numbered_path(stem, ext, exists)
  local i = 1
  while exists(stem .. "_" .. i .. ext) do i = i + 1 end
  return stem .. "_" .. i .. ext
end

-- Collects report lines under a byte cap and a wall-clock cap.
function M.new_budget(opts)
  local b = { bytes = 0, lines = {}, why = nil }
  local clock = opts.clock or os.clock
  local start = clock()

  function b:exhausted()
    if self.why then return true end
    if clock() - start > opts.max_seconds then self.why = "time cap" end
    return self.why ~= nil
  end

  function b:remaining() return math.max(0, opts.max_seconds - (clock() - start)) end

  function b:add(line)
    if self:exhausted() then return false end
    if self.bytes + #line + 1 > opts.max_bytes then self.why = "size cap"; return false end
    self.bytes = self.bytes + #line + 1
    self.lines[#self.lines + 1] = line
    return true
  end

  function b:text()
    local t = table.concat(self.lines, "\n") .. "\n"
    if self.why then t = t .. "-- report truncated: " .. self.why .. " reached (time or size)\n" end
    return t
  end
  return b
end

-- Fires once, `delay` seconds after the controller's class name stops containing the menu word.
function M.new_menu_watch(opts)
  local w = { fired = false, since = nil }
  function w:observe(now, class_name)
    if type(class_name) ~= "string" or self.fired then return false end
    if class_name:lower():find(opts.menu_word:lower(), 1, true) then
      self.since = nil
      return false
    end
    self.since = self.since or now
    if now - self.since >= opts.delay then
      self.fired = true
      return true
    end
    return false
  end
  return w
end

return M
