-- Enum values from the game's own headers (ArkansasAdaptiveTriggers_enums.hpp, Arkansas_enums.hpp,
-- ArkansasLightBar_enums.hpp, D11AdaptiveTriggers_enums.hpp). Names and numbers are the header's.
local M = {}

local function enum(list)
  local e = { names = {}, numbers = {} }
  for _, p in ipairs(list) do e.names[p[2]] = p[1]; e.numbers[p[1]] = p[2] end
  -- Accepts a number, a name, or UE4SS's "EnumName::Value" form; returns the name or nil.
  function e.name(v)
    if type(v) == "number" then return e.names[v] end
    if type(v) == "string" then
      local n = v:match("([^:]+)$")
      if e.numbers[n] ~= nil then return n end
    end
    return nil
  end
  return e
end

-- EAdaptiveTriggerMode (ArkansasAdaptiveTriggers_enums.hpp)
M.trigger_mode = enum{ { "Disabled", 0 }, { "Melee", 1 }, { "Automatic", 2 }, { "Burst", 3 }, { "Charge", 4 }, { "SemiAutomatic", 5 }, { "BurstCharge", 6 }, { "Custom", 7 } }
-- EFireMode (Arkansas_enums.hpp): the property UFireMode.FireMode
M.fire_mode = enum{ { "None", 0 }, { "Automatic", 1 }, { "Burst", 2 }, { "Charge", 3 }, { "SemiAutomatic", 4 }, { "BurstCharge", 5 } }
-- EAdaptiveTriggerProfileType (D11AdaptiveTriggers_enums.hpp)
M.profile_type = enum{ { "None", 0 }, { "SlopeFeedback", 1 }, { "Feedback", 2 }, { "Vibration", 3 }, { "Weapon", 4 }, { "MultiPositionFeedback", 5 }, { "MultiPositionVibration", 6 } }
-- ELightBarEffectType, ELightBarStateName (ArkansasLightBar_enums.hpp)
M.effect = enum{ { "Solid", 0 }, { "TwoStateCycle", 1 }, { "Rainbow", 2 } }
M.bar_state = enum{ { "ZyraniumPoisoning", 0 }, { "MedKit", 1 }, { "TacticleTimeDilation", 2 }, { "NRayScanner", 3 }, { "ShieldProjector", 4 }, { "ZyraniumProximity", 5 } }
-- EStateOfBeing (Arkansas_enums.hpp)
M.state_of_being = enum{ { "Healthy", 0 }, { "GoingDown", 1 }, { "Downed", 2 }, { "Dying", 3 }, { "Dead", 4 } }

-- Which EAdaptiveTriggerMode a weapon uses. The headers list no property that says so, so this
-- is an inference: the five ranged names match EFireMode one for one, and a melee mode object
-- maps to Melee. Returns a name, or nil when it cannot be said.
function M.trigger_mode_for(fire_mode_value, is_melee)
  if is_melee then return "Melee" end
  local name = M.fire_mode.name(fire_mode_value)
  if name == nil or name == "None" then return nil end
  return name
end

-- A light bar state is "dead" for triggers when the health state is Downed or worse.
function M.is_dead(state_of_being_value)
  local n = M.state_of_being.name(state_of_being_value)
  return n ~= nil and M.state_of_being.numbers[n] >= 2
end

return M
