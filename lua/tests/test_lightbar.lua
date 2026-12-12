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
H.done("lightbar")
