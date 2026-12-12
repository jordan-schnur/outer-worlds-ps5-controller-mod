#include "ow2ds/haptics_pattern.h"

#include <algorithm>
#include <cmath>

namespace ow2ds {
namespace {

constexpr double kTwoPi = 2.0 * 3.14159265358979323846;
constexpr double kLevel = 0.8;
constexpr double kFade = 0.020;

double envelope(double t_in_part, double part_length) {
    return std::clamp(std::min(t_in_part, part_length - t_in_part) / kFade, 0.0, 1.0);
}

}  // namespace

StereoFrame haptics_test_pattern(double t) {
    if (!(t >= 0.0) || t >= kHapticsTestSeconds) return {};
    if (t < 3.0) {
        const double part_t = t - std::floor(t);
        const float v = static_cast<float>(kLevel * envelope(part_t, 1.0) *
                                           std::sin(kTwoPi * 60.0 * part_t));
        if (t < 1.0) return {v, 0.0f};
        if (t < 2.0) return {0.0f, v};
        return {v, v};
    }
    // Linear sweep: the phase is the integral of the rising frequency.
    constexpr double f0 = 30.0, f1 = 300.0, length = 2.0;
    const double s = t - 3.0;
    const double phase = kTwoPi * (f0 * s + (f1 - f0) * s * s / (2.0 * length));
    const float v = static_cast<float>(kLevel * envelope(s, length) * std::sin(phase));
    return {v, v};
}

}  // namespace ow2ds
