package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local fallback = require("ow2ds.fallback")

for _, mode in ipairs(fallback.MODE_ORDER) do
  for _, side in ipairs{ "left", "right" } do
    local l = fallback.line(mode, side)
    H.truthy(l, mode .. " " .. side .. " has a line")
    H.truthy(H.valid_line(l), mode .. " " .. side .. " valid: " .. tostring(l))
  end
end
H.eq(fallback.line("Disabled", "right"), "trigger right off", "disabled right")
H.eq(fallback.line("Disabled", "left"), "trigger left off", "disabled left")
H.eq(fallback.line("Melee", "left"), "trigger left off", "melee has no aim resistance")
H.truthy(fallback.line("Automatic", "right"):match("vibration"), "automatic vibrates")
H.truthy(fallback.line("SemiAutomatic", "right"):match("weapon"), "semi clicks")
H.truthy(fallback.line("Automatic", "left"):match("feedback"), "aim resists")
local distinct, seen = 0, {}
for _, m in ipairs{ "Automatic", "SemiAutomatic", "Burst", "Charge", "BurstCharge", "Melee" } do
  local l = fallback.line(m, "right")
  if not seen[l] then seen[l] = true; distinct = distinct + 1 end
end
H.eq(distinct, 6, "each active mode is distinct on the fire trigger")
-- accepts numbers and qualified names, nil/unknown give off
H.eq(fallback.line(fallback.MODE_NUMBERS.Burst, "right"), fallback.line("Burst", "right"), "numeric mode")
H.eq(fallback.line("EAdaptiveTriggerMode::Burst", "right"), fallback.line("Burst", "right"), "qualified mode")
H.eq(fallback.line(nil, "right"), "trigger right off", "nil mode")
H.eq(fallback.line("Nope", "left"), "trigger left off", "unknown mode")
H.eq(fallback.profile("Nope", "left"), nil, "unknown mode has no profile")
H.done("fallback")
