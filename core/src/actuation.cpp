#include "ow2ds/actuation.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <type_traits>
#include <variant>

namespace ow2ds {

namespace {

// XInput's conventional trigger threshold. Only used to decide whether the
// game currently believes the trigger is down while no effect is applied.
constexpr int kGameThreshold = 30;
// Hysteresis floor between press and release, in raw units, so sensor noise
// at the press point cannot chatter.
constexpr int kMinGap = 6;

int clamp_int(long v, int lo, int hi) { return static_cast<int>(std::clamp<long>(v, lo, hi)); }

// NaN from a hostile config falls back to 0 rather than propagating.
int zone_raw(int zone, const ActuationConfig& c) {
    const double width = std::isfinite(c.zone_width) ? c.zone_width : 25.5;
    const double offset = std::isfinite(c.zone_offset) ? c.zone_offset : 0.0;
    return clamp_int(std::lround(offset + zone * width), 0, 255);
}

// The zone where resistance first appears and whether the effect has a break
// at all, as {press zone raw, release zone raw}; nullopt passes through.
std::optional<ActuationPoints> raw_points(const TriggerArgs& effect, const ActuationConfig& c) {
    return std::visit(
        [&](const auto& e) -> std::optional<ActuationPoints> {
            using T = std::decay_t<decltype(e)>;
            if constexpr (std::is_same_v<T, TriggerWeapon>) {
                // A weapon with no strength has no click to line up with.
                if (e.strength == 0) return std::nullopt;
                return ActuationPoints{true, zone_raw(e.end, c), zone_raw(e.start, c)};
            } else if constexpr (std::is_same_v<T, TriggerFeedback>) {
                if (e.strength == 0) return std::nullopt;
                const int z = zone_raw(e.position, c);
                return ActuationPoints{true, z + c.feedback_offset, z};
            } else if constexpr (std::is_same_v<T, TriggerSlope>) {
                const int z = zone_raw(e.start_position, c);
                return ActuationPoints{true, z + c.feedback_offset, z};
            } else if constexpr (std::is_same_v<T, TriggerMultiFeedback>) {
                for (std::size_t i = 0; i < e.strengths.size(); ++i)
                    if (e.strengths[i] != 0) {
                        const int z = zone_raw(static_cast<int>(i), c);
                        return ActuationPoints{true, z + c.feedback_offset, z};
                    }
                return std::nullopt;
            } else {
                return std::nullopt;  // Off and the vibrations
            }
        },
        effect);
}

}  // namespace

ActuationPoints actuation_points(const TriggerArgs& effect, const ActuationConfig& config) {
    if (!config.enabled) return {};
    auto p = raw_points(effect, config);
    if (!p) return {};
    // No setting may leave the trigger unable to fire: the press point is
    // capped, and always sits above a release point that is at least 1 so a
    // fully released trigger (raw 0) always lets go.
    const int cap = clamp_int(config.max_press_point, 32, 250);
    p->press = clamp_int(p->press, 2, cap);
    p->release = clamp_int(p->release, 1, std::max(1, p->press - std::min(kMinGap, p->press - 1)));
    return *p;
}

void Actuation::set_effect(const TriggerArgs& effect, const ActuationConfig& config) {
    if (!changed_) was_active_ = points_.active;
    config_ = config;
    points_ = actuation_points(effect, config);
    changed_ = true;
}

std::uint8_t Actuation::report(std::uint8_t raw_value) {
    const int raw = raw_value;
    const bool was_active_down = game_down_;

    if (!points_.active) {
        pressed_ = false;
        if (changed_ && was_active_ && !was_active_down && raw >= kGameThreshold) {
            // The game was told "released" and the finger is still down.
            suppress_ = true;
        }
        changed_ = false;
        if (suppress_) {
            if (raw >= kGameThreshold) {
                game_down_ = false;
                return 0;
            }
            suppress_ = false;
        }
        game_down_ = raw >= kGameThreshold;
        return raw_value;
    }

    suppress_ = false;
    if (changed_) {
        // A mid-pull change: a game that already sees the trigger down keeps
        // seeing it down while the finger stays above the new release point,
        // so the swap cannot produce a release and a second press.
        pressed_ = was_active_down && raw >= points_.release;
        changed_ = false;
    }
    if (pressed_) {
        if (raw < points_.release) pressed_ = false;
    } else if (raw >= points_.press) {
        pressed_ = true;
    }
    game_down_ = pressed_;
    if (!pressed_) return 0;
    if (config_.pressed_full) return 255;

    const int floor = clamp_int(config_.min_pressed, 1, 255);
    const int span = 255 - points_.press;
    if (span <= 0 || raw <= points_.press) return static_cast<std::uint8_t>(floor);
    const long v = floor + static_cast<long>(raw - points_.press) * (255 - floor) / span;
    return static_cast<std::uint8_t>(clamp_int(v, floor, 255));
}

}  // namespace ow2ds
