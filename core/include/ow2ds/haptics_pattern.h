#pragma once

#include "ow2ds/haptics_dsp.h"

namespace ow2ds {

inline constexpr double kHapticsTestSeconds = 5.0;

// The pattern `ow2ds_tool haptics-test` plays, as a function of time so any
// sender rate can sample it: 1 s of 60 Hz on the left, 1 s on the right, 1 s
// on both, then a 2 s sweep from 30 to 300 Hz on both, then silence. Each
// part fades in and out over 20 ms so the edges do not click.
StereoFrame haptics_test_pattern(double t);

}  // namespace ow2ds
