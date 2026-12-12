#include "ow2ds/lightbar.h"

#include <cmath>
#include <type_traits>

namespace ow2ds {
namespace {

constexpr double kPi = 3.14159265358979323846;

std::uint8_t to_byte(double v) {
    if (!(v > 0.0)) return 0;
    if (v >= 255.0) return 255;
    return static_cast<std::uint8_t>(v + 0.5);
}

// Fraction of the period elapsed, in [0, 1). Times before the start, a
// non-positive period or a NaN clock all count as the start so a bad input
// shows a steady colour rather than garbage.
double phase(double elapsed, double period) {
    if (!(elapsed > 0.0) || !(period > 0.0)) return 0.0;
    const double p = std::fmod(elapsed, period) / period;
    return p >= 0.0 && p < 1.0 ? p : 0.0;
}

Rgb hue_to_rgb(double hue_degrees) {
    const double h = hue_degrees / 60.0;
    const double x = 1.0 - std::fabs(std::fmod(h, 2.0) - 1.0);
    double r = 0, g = 0, b = 0;
    if (h < 1) { r = 1; g = x; }
    else if (h < 2) { r = x; g = 1; }
    else if (h < 3) { g = 1; b = x; }
    else if (h < 4) { g = x; b = 1; }
    else if (h < 5) { r = x; b = 1; }
    else { r = 1; b = x; }
    return Rgb{to_byte(r * 255.0), to_byte(g * 255.0), to_byte(b * 255.0)};
}

std::uint8_t lerp(std::uint8_t a, std::uint8_t b, double w) {
    return to_byte(a + (static_cast<double>(b) - a) * w);
}

}  // namespace

LightbarAnimator::LightbarAnimator(Rgb default_color)
    : default_(default_color), mode_(LightbarSolid{default_color}) {}

void LightbarAnimator::set(const LightbarMode& mode, double now_seconds) {
    mode_ = mode;
    start_ = now_seconds;
    resting_ = false;
}

void LightbarAnimator::reset(double now_seconds) {
    set(LightbarSolid{default_}, now_seconds);
    resting_ = true;
}

void LightbarAnimator::set_default(Rgb color) {
    default_ = color;
    if (resting_) mode_ = LightbarSolid{color};
}

Rgb LightbarAnimator::color_at(double now_seconds) const {
    if (resting_) return default_;
    const double elapsed = now_seconds - start_;
    return std::visit(
        [&](const auto& m) -> Rgb {
            using T = std::decay_t<decltype(m)>;
            if constexpr (std::is_same_v<T, LightbarSolid>) {
                return m.color;
            } else if constexpr (std::is_same_v<T, LightbarCycle>) {
                if (!flashing_) return m.first;
                // Cosine ease so the fade is smooth at both turnarounds: exactly
                // first at phase 0 and exactly second at phase 0.5.
                const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * phase(elapsed, m.seconds));
                return Rgb{lerp(m.first.r, m.second.r, w), lerp(m.first.g, m.second.g, w),
                           lerp(m.first.b, m.second.b, w)};
            } else {
                if (!flashing_) return default_;
                return hue_to_rgb(360.0 * phase(elapsed, m.seconds));
            }
        },
        mode_);
}

bool LightbarAnimator::animated() const {
    return !std::holds_alternative<LightbarSolid>(mode_);
}

}  // namespace ow2ds
