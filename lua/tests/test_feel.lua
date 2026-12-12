package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local feel = require("ow2ds.feel")

-- seconds to whole milliseconds; anything not a time in (0, 5] s is unknown (0)
H.eq(feel.ms(0.1), 100, "0.1 s"); H.eq(feel.ms(0.0666), 67, "rounded"); H.eq(feel.ms(5), 5000, "5 s")
for _, bad in ipairs{ 0, -0.1, 5.01, 1 / 0, 0 / 0, "0.1", nil, {} } do H.eq(feel.ms(bad), 0, "unknown: " .. tostring(bad)) end

-- describe: the firing description from the fire mode's members
local d = feel.describe("Automatic", { ShotTime = 0.1 })
H.eq(d.mode, "automatic", "mode token"); H.eq(d.interval, 100, "interval from ShotTime"); H.eq(d.count, 0, "no count"); H.eq(d.charge, 0, "no charge")
d = feel.describe("Burst", { ShotTime = 0.5, ShotsPerBurst = 3, BurstDuration = 0.24 })
H.eq(d.interval, 80, "burst interval from BurstDuration / ShotsPerBurst"); H.eq(d.count, 3, "burst count")
d = feel.describe("Burst", { ShotTime = 0.09, ShotsPerBurst = 3 })
H.eq(d.interval, 90, "no burst duration: ShotTime"); H.eq(d.count, 3, "count")
d = feel.describe("Burst", { ShotsPerBurst = 40, BurstDuration = 0.5 })
H.eq(d.count, 0, "an implausible count is unknown"); H.eq(d.interval, 0, "and no interval without a count or ShotTime")
d = feel.describe("Charge", { ShotTime = 0.6, ChargeDuration = 1.5 })
H.eq(d.mode, "charge", "charge"); H.eq(d.charge, 1500, "charge time")
H.eq(feel.describe("BurstCharge", { ChargeDuration = 31 }).charge, 0, "charge past 30 s is unknown")
H.eq(feel.describe("Melee", nil).mode, "melee", "melee needs no members")
H.eq(feel.describe("SemiAutomatic", {}).interval, 0, "nothing read: all unknown")
H.eq(feel.describe("Custom", {}), nil, "Custom has no firing description")
H.eq(feel.describe(nil, {}), nil, "unknown mode")

-- lines
H.eq(feel.line("right", feel.describe("Burst", { ShotsPerBurst = 3, BurstDuration = 0.24 })), "triggerfeel right burst 80 3 0", "line")
H.eq(feel.line("right", nil), "triggerfeel right off", "off")
H.eq(feel.line("middle", nil), nil, "bad side")
H.all_valid({ feel.line("right", feel.describe("Charge", { ChargeDuration = 1.5 })), feel.line("left", nil) }, "feel")

H.done("test_feel")
