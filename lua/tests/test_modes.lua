package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local m = require("ow2ds.modes")

-- values from the headers
H.eq(m.trigger_mode.numbers.Melee, 1, "EAdaptiveTriggerMode.Melee"); H.eq(m.trigger_mode.numbers.SemiAutomatic, 5, "SemiAutomatic"); H.eq(m.trigger_mode.numbers.Custom, 7, "Custom")
H.eq(m.fire_mode.numbers.Charge, 3, "EFireMode.Charge"); H.eq(m.fire_mode.numbers.SemiAutomatic, 4, "EFireMode.SemiAutomatic"); H.eq(m.fire_mode.numbers.BurstCharge, 5, "BurstCharge")
H.eq(m.profile_type.numbers.SlopeFeedback, 1, "profile SlopeFeedback"); H.eq(m.profile_type.numbers.Weapon, 4, "profile Weapon"); H.eq(m.profile_type.numbers.MultiPositionVibration, 6, "profile MultiPositionVibration")
H.eq(m.effect.numbers.Rainbow, 2, "Rainbow"); H.eq(m.bar_state.numbers.TacticleTimeDilation, 2, "TTD spelled as the header spells it"); H.eq(m.bar_state.numbers.ZyraniumProximity, 5, "proximity")
-- number, name and qualified name
H.eq(m.fire_mode.name(2), "Burst", "number"); H.eq(m.fire_mode.name("Burst"), "Burst", "name"); H.eq(m.fire_mode.name("EFireMode::Burst"), "Burst", "qualified")
H.eq(m.fire_mode.name(99), nil, "unknown number"); H.eq(m.fire_mode.name("Nope"), nil, "unknown name"); H.eq(m.fire_mode.name(nil), nil, "nil")
-- EFireMode to EAdaptiveTriggerMode
for _, n in ipairs{ "Automatic", "Burst", "Charge", "SemiAutomatic", "BurstCharge" } do
  H.eq(m.trigger_mode_for(n, false), n, n .. " maps to the same name")
  H.truthy(m.trigger_mode.numbers[n] ~= nil, n .. " is a trigger mode")
end
H.eq(m.trigger_mode_for("None", false), nil, "None says nothing")
H.eq(m.trigger_mode_for(nil, false), nil, "unreadable says nothing")
H.eq(m.trigger_mode_for(nil, true), "Melee", "a melee mode object is Melee")
H.eq(m.is_dead(0), false, "healthy"); H.eq(m.is_dead(1), false, "going down"); H.eq(m.is_dead(2), true, "downed"); H.eq(m.is_dead(4), true, "dead"); H.eq(m.is_dead(nil), false, "unreadable is not dead")
H.done("modes")
