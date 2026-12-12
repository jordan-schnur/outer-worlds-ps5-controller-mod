package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
for _, l in ipairs{ "trigger left off", "trigger right weapon 2 3 0", "lightbar rainbow 2.5", "lightbar reset", "trigger left slope 1 8 1 7",
  "trigger left multifeedback 0 1 2 3 4 5 6 7 8 0" } do
  H.truthy(H.valid_line(l), l)
end
for _, l in ipairs{ "trigger right weapon 4 4 1", "trigger right weapon 1 4 1", "trigger left feedback 10 1", "trigger left slope 3 2 1 1", "trigger left slope 3 5 1 1 1",
  "trigger left slope 0 2 0 1", "lightbar cycle 1 2 3 4 5 6 0", "lightbar solid 256 0 0", "trigger x off", "trigger  left off", "trigger left multifeedback 1 2" } do
  H.eq(H.valid_line(l), false, l)
end
H.done("validator")
