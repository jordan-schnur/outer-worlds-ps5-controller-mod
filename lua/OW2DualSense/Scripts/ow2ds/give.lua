-- Developer command: give the player one named item. Only built when dev_give is on, and only ever
-- run by the player typing the command; nothing here is called from the poll. All game access goes
-- through game.give (one breadcrumbed step per lookup and for the call). This file decides whether
-- to try: known name, whole-number count, a ready world, a real player, the game thread.
local M = {}
local Give = {}
Give.__index = Give

-- Short names. Every path is a blueprint class from the game's pak index (.recon/paklist/files.txt) and
-- data/weapon_stats.json; none is guessed. `note` is shown by `list`.
local W = "/Game/Blueprints/WEAP/"
M.ITEMS = {
  tactical_rifle = { path = W .. "Class_MR/Tactical/Base/Weapon_MR_Tactical_BASE.Weapon_MR_Tactical_BASE_C", note = "tactical marksman rifle" },
  sniper = { path = W .. "Class_SR/Accurate/Base/Weapon_SR_Accurate_BASE.Weapon_SR_Accurate_BASE_C", note = "semi-automatic sniper rifle" },
  shotgun = { path = W .. "Class_SG/Pump/Base/Weapon_SG_Pump_BASE.Weapon_SG_Pump_BASE_C", note = "pump shotgun" },
  smg = { path = W .. "Class_SMG/WildSpray/Base/Weapon_SMG_WildSpray_BASE.Weapon_SMG_WildSpray_BASE_C", note = "wild spray SMG" },
  charge = { path = W .. "Class_PI/Goo/Base/Weapon_PI_Goo_BASE.Weapon_PI_Goo_BASE_C", note = "goo pistol (a charge weapon)" },
  charge_rifle = { path = W .. "Class_MR/Standard/Base/Weapon_MR_Standard_BASE.Weapon_MR_Standard_BASE_C", note = "standard marksman rifle (a charge weapon)" },
  inhaler = { path = "/Game/Blueprints/Item/Inhaler/InhalerCharge_Crafting.InhalerCharge_Crafting_C", note = "inhaler charge (the player's med kit)" },
}

local MAX_COUNT = 99

local function sorted_names()
  local t = {}
  for n in pairs(M.ITEMS) do t[#t + 1] = n end
  table.sort(t)
  return t
end

-- env: game (controller, read, give), log, ready() -> bool (the settle guard), on_game_thread(fn) -> bool
function M.new(env)
  return setmetatable({ game = env.game, log = env.log, ready = env.ready, on_game_thread = env.on_game_thread }, Give)
end

function Give:list()
  local lines = {}
  for _, n in ipairs(sorted_names()) do lines[#lines + 1] = ("%s (%s)"):format(n, M.ITEMS[n].note) end
  return table.concat(lines, ", ")
end

local function lookup(arg)
  local key = arg:lower()
  if M.ITEMS[key] then return key, M.ITEMS[key] end
  for n, it in pairs(M.ITEMS) do if it.path == arg then return n, it end end
end

-- params: the console command's arguments. Returns the text to print on the console. The work itself
-- runs later, on the game thread.
function Give:handle(params)
  params = params or {}
  if type(params[1]) == "string" and params[1]:lower() == "ow2ds_give" then params = { table.unpack(params, 2) } end
  local arg = params[1]
  if type(arg) ~= "string" or arg == "" then return "usage: ow2ds_give <name> [count]; names: " .. self:list() end
  if arg:lower() == "list" then return "names: " .. self:list() end
  local name, item = lookup(arg)
  if not item then
    self.log.warn("give: refused unknown name " .. arg)
    return "unknown item '" .. arg .. "'; names: " .. self:list()
  end
  local count = 1
  if params[2] ~= nil then
    local c = params[2]
    count = type(c) == "string" and c:match("^%d+$") and tonumber(c) or nil
    if not count or count < 1 or count > MAX_COUNT then
      self.log.warn("give: refused count " .. tostring(c))
      return "count must be a whole number from 1 to " .. MAX_COUNT
    end
  end
  if type(self.on_game_thread) ~= "function" then
    self.log.warn("give: refused " .. name .. ": no way to run on the game thread")
    return "refused: cannot run on the game thread"
  end
  local queued = self.on_game_thread(function() self:execute(name, item, count) end)
  if not queued then
    self.log.warn("give: refused " .. name .. ": the game thread did not take the work")
    return "refused: cannot run on the game thread"
  end
  return ("queued: %s x%d (the result is in the mod log)"):format(name, count)
end

-- On the game thread. Never raises.
function Give:execute(name, item, count)
  local tag = ("give: %s x%d"):format(name, count)
  local ok, err = pcall(function()
    if not self.ready() then self.log.warn(tag .. ": refused (the world is loading or settling, or there is no player yet)"); return end
    local pc = self.game.controller()
    if pc == nil then self.log.warn(tag .. ": refused (no player controller)"); return end
    local pawn, status = self.game.read("give.pawn", pc, "Pawn")
    if pawn == nil then self.log.warn(tag .. ": refused (no player character: " .. tostring(status) .. ")"); return end
    local gave, why = self.game.give(item.path, count)
    if gave then self.log.info(tag .. ": ok") else self.log.warn(tag .. ": failed (" .. tostring(why) .. ")") end
  end)
  if not ok then self.log.warn(tag .. ": error: " .. tostring(err)) end
end

return M
