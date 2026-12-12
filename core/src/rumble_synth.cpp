#include "ow2ds/rumble_synth.h"

#include <cmath>

namespace ow2ds {
namespace {

constexpr double kTwoPi = 2.0 * 3.14159265358979323846;
constexpr double kSlewSeconds = 0.010;

float approach(float level, float target, float slew) {
    if (level < target) return std::fmin(level + slew, target);
    return std::fmax(level - slew, target);
}

}  // namespace

RumbleSynth::RumbleSynth(double sample_rate, float low_hz, float high_hz)
    : step_low_(kTwoPi * low_hz / sample_rate),
      step_high_(kTwoPi * high_hz / sample_rate),
      slew_(static_cast<float>(1.0 / (sample_rate * kSlewSeconds))) {}

void RumbleSynth::set(Rumble rumble) {
    target_low_ = rumble.low / 255.0f;
    target_high_ = rumble.high / 255.0f;
}

StereoFrame RumbleSynth::next() {
    level_low_ = approach(level_low_, target_low_, slew_);
    level_high_ = approach(level_high_, target_high_, slew_);
    const StereoFrame f{level_low_ * static_cast<float>(std::sin(phase_low_)),
                        level_high_ * static_cast<float>(std::sin(phase_high_))};
    phase_low_ = std::fmod(phase_low_ + step_low_, kTwoPi);
    phase_high_ = std::fmod(phase_high_ + step_high_, kTwoPi);
    return f;
}

}  // namespace ow2ds
