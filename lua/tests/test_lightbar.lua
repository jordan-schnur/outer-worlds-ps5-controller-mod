package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local lightbar = require("ow2ds.lightbar")
local E = require("ow2ds.modes").effect.numbers

local function C(r, g, b) return { R = r, G = g, B = b, A = 255 } end
H.eq(lightbar.to_line{ PresentationEffect = E.Solid, BaseColour = C(10, 200, 255) }, "lightbar solid 10 200 255", "solid FColor")
H.eq(lightbar.to_line{ PresentationEffect = "Solid", BaseColour = C(1, 1, 1) }, "lightbar solid 1 1 1", "FColor 1,1,1 is near black, not white")
H.eq(lightbar.to_line{ PresentationEffect = "Solid", BaseColour = { r = 0, g = 255, b = 0 } }, "lightbar solid 0 255 0", "lowercase keys")
H.eq(lightbar.to_line{ PresentationEffect = "Solid", BaseColour = C(-3, 300, 0) }, "lightbar solid 0 255 0", "clamped")
H.eq(lightbar.to_line{ PresentationEffect = E.TwoStateCycle, BaseColour = C(255, 0, 0), SecondaryColour = C(0, 0, 255), ColorCycleDuration = 2 }, "lightbar cycle 255 0 0 0 0 255 2", "cycle")
H.eq(lightbar.to_line{ PresentationEffect = "TwoStateCycle", BaseColour = C(255, 0, 0), SecondaryColour = C(0, 0, 255), ColorCycleDuration = 1.25 }, "lightbar cycle 255 0 0 0 0 255 1.25", "decimal duration")
H.eq(lightbar.to_line{ PresentationEffect = "TwoStateCycle", BaseColour = C(255, 0, 0), SecondaryColour = C(0, 0, 255), ColorCycleDuration = 0 }, "lightbar solid 255 0 0", "no duration is solid")
H.eq(lightbar.to_line{ PresentationEffect = "TwoStateCycle", BaseColour = C(255, 0, 0), SecondaryColour = C(0, 0, 255), ColorCycleDuration = 0.0001 }, "lightbar solid 255 0 0", "tiny duration is solid")
H.eq(lightbar.to_line{ PresentationEffect = E.Rainbow, ColorCycleDuration = 4 }, "lightbar rainbow 4", "rainbow")
H.eq(lightbar.to_line{ PresentationEffect = "Rainbow" }, "lightbar reset", "rainbow without duration")
H.eq(lightbar.to_line(nil), "lightbar reset", "nil")
H.eq(lightbar.to_line{ PresentationEffect = "Solid" }, "lightbar reset", "no colour")
H.eq(lightbar.to_line{ PresentationEffect = 9, BaseColour = C(1, 0, 0) }, "lightbar reset", "bad effect")
H.eq(lightbar.to_line{ PresentationEffect = "ELightBarEffectType::Solid", BaseColour = C(0, 0, 255) }, "lightbar solid 0 0 255", "qualified")
H.eq(lightbar.solid({ 1, 2, 3 }), "lightbar solid 1 2 3", "solid helper")
H.eq(lightbar.rgb({ R = 1 }), nil, "partial colour")
H.all_valid({ lightbar.to_line{ PresentationEffect = E.Rainbow, ColorCycleDuration = 4 }, lightbar.solid({ 0, 0, 0 }) }, "lightbar")
-- flash-rate limit (design guide L8): a cycle may not change colour more than three times a second
do
  local two = { PresentationEffect = "TwoStateCycle", BaseColour = C(255, 0, 0), SecondaryColour = C(0, 0, 0), ColorCycleDuration = 0.5 }
  local lim, clamped = lightbar.limit_rate(two)
  H.eq(lim.ColorCycleDuration, lightbar.MIN_CYCLE_SECONDS, "a 0.5 s two-state cycle is stretched")
  H.eq(clamped, true, "and reported as stretched")
  H.eq(two.ColorCycleDuration, 0.5, "the input is not changed")
  H.eq(lightbar.to_line(lim), "lightbar cycle 255 0 0 0 0 0 0.67", "the line carries the stretched duration")
  local rb, c2 = lightbar.limit_rate{ PresentationEffect = "Rainbow", ColorCycleDuration = 0.2 }
  H.eq(lightbar.to_line(rb), "lightbar rainbow 0.67", "the 0.2 s med kit rainbow is stretched to the limit"); H.eq(c2, true, "reported")
  local ok, c3 = lightbar.limit_rate{ PresentationEffect = "TwoStateCycle", BaseColour = C(1, 2, 3), SecondaryColour = C(0, 0, 0), ColorCycleDuration = 2 }
  H.eq(ok.ColorCycleDuration, 2, "a slow cycle is untouched"); H.eq(c3, false, "and not reported")
  local solid = { PresentationEffect = "Solid", BaseColour = C(1, 2, 3), ColorCycleDuration = 0.1 }
  H.eq(select(2, lightbar.limit_rate(solid)), false, "a solid colour has no cycle to limit")
  H.eq(lightbar.limit_rate{ PresentationEffect = E.TwoStateCycle, ColorCycleDuration = 0.3 }.ColorCycleDuration, lightbar.MIN_CYCLE_SECONDS, "a numeric effect value")
  H.eq(lightbar.limit_rate(nil), nil, "nil")
  H.eq(lightbar.limit_rate{ PresentationEffect = "Rainbow" }.ColorCycleDuration, nil, "no duration stays none")
end
H.done("lightbar")
