package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local profile = require("ow2ds.profile")

local function line(p, side) return profile.to_line(side or "right", p) end

H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Feedback", FeedbackPosition = 3, FeedbackStrength = 5 }, "trigger right feedback 3 5", "feedback")
H.eq(line({ bEnableTriggers = true, AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 7 }, "left"), "trigger left weapon 4 6 7", "weapon")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Vibration", VibrationPosition = 2, VibrationAmplitude = 6, VibrationFrequency = 40 }, "trigger right vibration 2 6 40", "vibration")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "SlopeFeedback", SlopeStartPos = 1, SlopeEndPos = 7, SlopeStartStrength = 2, SlopeEndStrength = 8 }, "trigger right slope 1 7 2 8", "slope")
local ten = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 8 }
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "MultiPositionFeedback", MultiPosFBStrengths = ten }, "trigger right multifeedback 0 1 2 3 4 5 6 7 8 8", "multifb")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "MultiPositionVibration", MultiPosVibeFrequency = 30, MultiPosVibeAmplitudes = ten }, "trigger right multivibration 30 0 1 2 3 4 5 6 7 8 8", "multivibe")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "None" }, "trigger right off", "None type")

-- numeric type, and the name-to-number table is the one place the order lives
for name, n in pairs(profile.TYPE_NUMBERS) do
  H.eq(profile.type_name(n), name, "number->name " .. name)
end
H.eq(profile.type_name("EAdaptiveTriggerProfileType::Weapon"), "Weapon", "qualified name")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = profile.TYPE_NUMBERS.Feedback, FeedbackPosition = 1, FeedbackStrength = 1 }, "trigger right feedback 1 1", "numeric type")
H.eq(profile.type_name(99), nil, "unknown number")
H.eq(profile.type_name("Bogus"), nil, "unknown name")

-- off cases
H.eq(line{ bEnableTriggers = false, AdaptiveTriggerProfile = "Feedback", FeedbackPosition = 3, FeedbackStrength = 5 }, "trigger right off", "disabled")
H.eq(line(nil), "trigger right off", "nil profile")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Bogus" }, "trigger right off", "bad type")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Feedback" }, "trigger right off", "missing fields")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 5, WeaponEndPos = 5, WeaponStrength = 3 }, "trigger right off", "weapon end == start")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 6, WeaponEndPos = 2, WeaponStrength = 3 }, "trigger right off", "weapon end < start")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "SlopeFeedback", SlopeStartPos = 5, SlopeEndPos = 5, SlopeStartStrength = 2, SlopeEndStrength = 2 }, "trigger right off", "slope end == start")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "MultiPositionFeedback", MultiPosFBStrengths = {} }, "trigger right off", "empty multi")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Feedback", FeedbackPosition = 0 / 0, FeedbackStrength = 1 }, "trigger right off", "nan")

-- clamping
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Feedback", FeedbackPosition = 15, FeedbackStrength = -2 }, "trigger right feedback 9 0", "feedback clamp")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Feedback", FeedbackPosition = 2.6, FeedbackStrength = 4.4 }, "trigger right feedback 3 4", "rounds")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 0, WeaponEndPos = 9, WeaponStrength = 12 }, "trigger right weapon 2 8 8", "weapon clamp")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 8, WeaponEndPos = 9, WeaponStrength = 1 }, "trigger right weapon 7 8 1", "weapon start high")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Weapon", WeaponStartPos = 1, WeaponEndPos = 2, WeaponStrength = 1 }, "trigger right weapon 2 3 1", "weapon end lifted past start")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "Vibration", VibrationPosition = -1, VibrationAmplitude = 99, VibrationFrequency = 999 }, "trigger right vibration 0 8 255", "vibration clamp")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "SlopeFeedback", SlopeStartPos = 9, SlopeEndPos = 20, SlopeStartStrength = 0, SlopeEndStrength = 30 }, "trigger right slope 8 9 1 8", "slope clamp")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "MultiPositionFeedback", MultiPosFBStrengths = { 9, -1, 3 } }, "trigger right multifeedback 8 0 3 0 0 0 0 0 0 0", "multi pad and clamp")
H.eq(line{ bEnableTriggers = true, AdaptiveTriggerProfile = "MultiPositionVibration", MultiPosVibeFrequency = 500, MultiPosVibeAmplitudes = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 7 } }, "trigger right multivibration 255 1 1 1 1 1 1 1 1 1 1", "multivibe truncate")

-- sides
H.eq(profile.to_line("both", nil), "trigger both off", "both side")
H.eq(profile.to_line("middle", nil), nil, "bad side yields no line")
H.done("profile")
