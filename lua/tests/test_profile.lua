package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local profile = require("ow2ds.profile")
local modes = require("ow2ds.modes")

local function line(p, side) return profile.to_line(side or "right", p) end
local T = modes.profile_type.numbers

H.eq(line{ ProfileType = T.Feedback, FeedbackPosition = 3, FeedbackStrength = 5 }, "trigger right feedback 3 5", "feedback")
H.eq(line({ ProfileType = T.Weapon, WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 7 }, "left"), "trigger left weapon 4 6 7", "weapon")
H.eq(line{ ProfileType = T.Vibration, VibrationPosition = 2, VibrationAmplitude = 6, VibrationFrequency = 40 }, "trigger right vibration 2 6 40", "vibration")
H.eq(line{ ProfileType = T.SlopeFeedback, SlopeStartPos = 1, SlopeEndPos = 7, SlopeStartStrength = 2, SlopeEndStrength = 8 }, "trigger right slope 1 7 2 8", "slope")
-- ten zones, in order, as numbers or as { Value = n } structs
H.eq(line{ ProfileType = T.MultiPositionFeedback, MultiPosFBStrengths = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 8 } }, "trigger right multifeedback 0 1 2 3 4 5 6 7 8 8", "multifeedback ten zones")
H.eq(line{ ProfileType = T.MultiPositionFeedback, MultiPosFBStrengths = { { Value = 1 }, { Value = 1 }, { Value = 2 }, { Value = 2 }, { Value = 3 }, { Value = 3 }, { Value = 4 }, { Value = 4 }, { Value = 5 }, { Value = 5 } } }, "trigger right multifeedback 1 1 2 2 3 3 4 4 5 5", "multifeedback structs")
H.eq(line{ ProfileType = T.MultiPositionVibration, MultiPosVibeFrequency = 30, MultiPosVibeAmplitudes = { 1, 2, 3, 4, 5, 6, 7, 8, 8, 8 } }, "trigger right multivibration 30 1 2 3 4 5 6 7 8 8 8", "multivibration ten zones")
H.eq(line{ ProfileType = T.MultiPositionFeedback, MultiPosFBStrengths = { Value = 5 } }, "trigger right off", "a single value is not ten zones")
H.eq(line{ ProfileType = T.MultiPositionFeedback, MultiPosFBStrengths = 3 }, "trigger right off", "a bare number is not ten zones")
H.eq(line{ ProfileType = T.MultiPositionFeedback, MultiPosFBStrengths = { 1, 2, 3 } }, "trigger right off", "fewer than ten zones")
H.eq(line{ ProfileType = T.None }, "trigger right off", "None")
-- names and the qualified form
H.eq(line{ ProfileType = "Weapon", WeaponStartPos = 3, WeaponEndPos = 5, WeaponStrength = 1 }, "trigger right weapon 3 5 1", "name")
H.eq(line{ ProfileType = "EAdaptiveTriggerProfileType::Feedback", FeedbackPosition = 1, FeedbackStrength = 1 }, "trigger right feedback 1 1", "qualified")
-- the header's order, not the old guess: 1 is SlopeFeedback, 4 is Weapon
H.eq(line{ ProfileType = 1, SlopeStartPos = 0, SlopeEndPos = 9, SlopeStartStrength = 1, SlopeEndStrength = 2 }, "trigger right slope 0 9 1 2", "1 is SlopeFeedback")
H.eq(line{ ProfileType = 4, WeaponStartPos = 2, WeaponEndPos = 3, WeaponStrength = 0 }, "trigger right weapon 2 3 0", "4 is Weapon")
-- off cases
H.eq(line(nil), "trigger right off", "nil")
H.eq(line{ ProfileType = 99 }, "trigger right off", "unknown type")
H.eq(line{ ProfileType = T.Feedback }, "trigger right off", "missing fields")
H.eq(line{ ProfileType = T.Weapon, WeaponStartPos = 5, WeaponEndPos = 5, WeaponStrength = 3 }, "trigger right off", "weapon end == start")
H.eq(line{ ProfileType = T.Weapon, WeaponStartPos = 6, WeaponEndPos = 2, WeaponStrength = 3 }, "trigger right off", "weapon end < start")
H.eq(line{ ProfileType = T.SlopeFeedback, SlopeStartPos = 5, SlopeEndPos = 5, SlopeStartStrength = 2, SlopeEndStrength = 2 }, "trigger right off", "slope end == start")
H.eq(line{ ProfileType = T.MultiPositionFeedback }, "trigger right off", "no multi value")
H.eq(line{ ProfileType = T.Feedback, FeedbackPosition = 0 / 0, FeedbackStrength = 1 }, "trigger right off", "nan")
-- clamping
H.eq(line{ ProfileType = T.Feedback, FeedbackPosition = 15, FeedbackStrength = -2 }, "trigger right feedback 9 0", "feedback clamp")
H.eq(line{ ProfileType = T.Feedback, FeedbackPosition = 2.6, FeedbackStrength = 4.4 }, "trigger right feedback 3 4", "rounds")
H.eq(line{ ProfileType = T.Weapon, WeaponStartPos = 0, WeaponEndPos = 9, WeaponStrength = 12 }, "trigger right weapon 2 8 8", "weapon clamp")
H.eq(line{ ProfileType = T.Weapon, WeaponStartPos = 8, WeaponEndPos = 9, WeaponStrength = 1 }, "trigger right weapon 7 8 1", "weapon start high")
H.eq(line{ ProfileType = T.Weapon, WeaponStartPos = 1, WeaponEndPos = 2, WeaponStrength = 1 }, "trigger right weapon 2 3 1", "end lifted past start")
H.eq(line{ ProfileType = T.Vibration, VibrationPosition = -1, VibrationAmplitude = 99, VibrationFrequency = 999 }, "trigger right vibration 0 8 255", "vibration clamp")
H.eq(line{ ProfileType = T.SlopeFeedback, SlopeStartPos = 9, SlopeEndPos = 20, SlopeStartStrength = 0, SlopeEndStrength = 30 }, "trigger right slope 8 9 1 8", "slope clamp")
H.eq(line{ ProfileType = T.MultiPositionFeedback, MultiPosFBStrengths = { 99, 99, 99, 99, 99, 99, 99, 99, 99, -1 } }, "trigger right multifeedback 8 8 8 8 8 8 8 8 8 0", "multi clamp")
H.eq(line{ ProfileType = T.MultiPositionVibration, MultiPosVibeFrequency = 500, MultiPosVibeAmplitudes = { -3, -3, -3, -3, -3, -3, -3, -3, -3, -3 } }, "trigger right multivibration 255 0 0 0 0 0 0 0 0 0 0", "multivibe clamp")
H.eq(profile.to_line("both", nil), "trigger both off", "both side")
H.eq(profile.to_line("middle", nil), nil, "bad side yields no line")
H.eq(profile.priority{ Priority = 3 }, 3, "priority"); H.eq(profile.priority(nil), nil, "no priority")
-- every line from every type is protocol-valid
for _, p in ipairs{
  { ProfileType = T.Feedback, FeedbackPosition = 9, FeedbackStrength = 8 }, { ProfileType = T.Weapon, WeaponStartPos = 2, WeaponEndPos = 8, WeaponStrength = 8 },
  { ProfileType = T.Vibration, VibrationPosition = 0, VibrationAmplitude = 0, VibrationFrequency = 0 }, { ProfileType = T.SlopeFeedback, SlopeStartPos = 0, SlopeEndPos = 9, SlopeStartStrength = 1, SlopeEndStrength = 8 },
  { ProfileType = T.MultiPositionFeedback, MultiPosFBStrengths = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } }, { ProfileType = T.MultiPositionVibration, MultiPosVibeFrequency = 0, MultiPosVibeAmplitudes = { 8, 8, 8, 8, 8, 8, 8, 8, 8, 8 } },
} do H.all_valid({ line(p, "left"), line(p, "right") }, "profile") end
H.done("profile")
