#pragma once

#include "ow2ds/haptics_dsp.h"
#include "ow2ds/xinput_map.h"

namespace ow2ds {

// Turns XInput's two motor levels into actuator waveforms, so a game's own
// rumble is felt through the voice coils in audio mode. The heavy (low,
// left) motor drives the left actuator and the light (high, right) motor the
// right one, as on an Xbox pad. The carrier frequencies are ours to choose
// (Config::haptics_rumble_low_hz and _high_hz, default 70 and 180 Hz): low
// enough to feel like a weight and a buzz respectively, and well under the
// 1.5 kHz the Bluetooth stream can carry.
//
// Phase runs on continuously and the level slews over about 10 ms, so level
// changes never click.
class RumbleSynth {
public:
    RumbleSynth(double sample_rate, float low_hz, float high_hz);
    void set(Rumble rumble);
    StereoFrame next();

private:
    double step_low_, step_high_;  // radians per sample
    double phase_low_ = 0, phase_high_ = 0;
    float target_low_ = 0, target_high_ = 0;
    float level_low_ = 0, level_high_ = 0;
    float slew_;  // largest level change per sample
};

}  // namespace ow2ds
