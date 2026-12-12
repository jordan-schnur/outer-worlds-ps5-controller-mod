#include "ow2ds/actuation.h"
#include "ow2ds/controller_state.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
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
// What a pad with no effect applied reports in its status byte (idle, zone 9).
constexpr std::uint8_t kIdleStatus = 0x09;
// A status byte of exactly 0 never occurs while an effect is applied (the
// zone nibble rests at the effect's start zone, 2 or more for a Weapon), so
// this many reports under pull with a 0 byte means the pad is not reporting.
// About a second at the USB report rate.
constexpr int kImplausibleReports = 250;
// Reports with raw below this are the trigger at rest, not under pull.
constexpr int kUnderPull = 30;
// A zone flicker at a zone edge must not release a press: the raw value has to
// have moved back this far from where the press happened.
constexpr int kReleaseMargin = 4;
// A press forced by the safe maximum releases this far below it.
constexpr int kLatchMargin = 20;
constexpr int kStatusMaxZone = 8;  // by the measured fit, zone 9 is past full travel
// A travel summary is worth logging after this many reports spanning this
// much raw travel.
constexpr int kTravelSamples = 150;
constexpr int kTravelSpread = 100;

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
    if (!config.enabled || config.mode == ActuationMode::Off) return {};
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

namespace {

// The first zone with resistance, for the effects that have no break.
int first_resisting_zone(const TriggerArgs& effect) {
    return std::visit(
        [](const auto& e) -> int {
            using T = std::decay_t<decltype(e)>;
            if constexpr (std::is_same_v<T, TriggerFeedback>) return e.position;
            else if constexpr (std::is_same_v<T, TriggerSlope>) return e.start_position;
            else if constexpr (std::is_same_v<T, TriggerMultiFeedback>) {
                for (std::size_t i = 0; i < e.strengths.size(); ++i)
                    if (e.strengths[i] != 0) return static_cast<int>(i);
                return 0;
            } else return 0;
        },
        effect);
}

void widen(TravelRange& r, int raw) {
    r.min = std::min(r.min, raw);
    r.max = std::max(r.max, raw);
}

}  // namespace

std::string describe_travel(const TravelSummary& t) {
    std::string out;
    const auto add = [&](const char* label, const std::array<TravelRange, 16>& ranges) {
        for (std::size_t i = 0; i < ranges.size(); ++i) {
            if (!ranges[i].seen()) continue;
            if (!out.empty()) out += out.back() == '|' ? " " : "; ";
            out += std::string(label) + " " + std::to_string(i) + ": raw " +
                   std::to_string(ranges[i].min) + "-" + std::to_string(ranges[i].max);
        }
    };
    add("status", t.by_status);
    if (!out.empty()) out += " |";
    add("zone", t.by_zone);
    return out;
}

void Actuation::set_effect(const TriggerArgs& effect, const ActuationConfig& config) {
    if (has_effect_ && effect == effect_ && config == config_) return;
    if (!changed_) was_active_ = points_.active;
    has_effect_ = true;
    effect_ = effect;
    config_ = config;
    points_ = actuation_points(effect, config);
    changed_ = true;

    status_weapon_ = points_.active && std::holds_alternative<TriggerWeapon>(effect);
    status_zone_ = points_.active && !status_weapon_;
    first_zone_ = first_resisting_zone(effect);
    zero_run_ = 0;
    implausible_ = false;
    cap_latched_ = false;
    travel_ = TravelSummary{};
    travel_min_ = 256;
    travel_max_ = -1;
    travel_reported_ = false;
}

ActuationMethod Actuation::method() const noexcept {
    if (!points_.active) return ActuationMethod::Passthrough;
    if (config_.mode == ActuationMode::Status && (status_weapon_ || status_zone_) && !implausible_)
        return ActuationMethod::Status;
    return ActuationMethod::Raw;
}

std::optional<TravelSummary> Actuation::take_travel() {
    if (travel_reported_ || travel_.samples < kTravelSamples ||
        travel_max_ - travel_min_ < kTravelSpread)
        return std::nullopt;
    travel_reported_ = true;
    return travel_;
}

std::uint8_t Actuation::report(std::uint8_t raw_value, std::uint8_t status_byte, bool status_trusted) {
    const int raw = raw_value;
    const bool was_active_down = game_down_;

    if (status_trusted && has_effect_ && !std::holds_alternative<TriggerOff>(effect_)) {
        ++travel_.samples;
        widen(travel_.by_status[trigger_status(status_byte)], raw);
        widen(travel_.by_zone[status_byte & 0x0F], raw);
        travel_min_ = std::min(travel_min_, raw);
        travel_max_ = std::max(travel_max_, raw);
        if (status_byte != 0) {
            zero_run_ = 0;
            implausible_ = false;
        } else if (raw >= kUnderPull && ++zero_run_ >= kImplausibleReports) {
            implausible_ = true;
        }
    }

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
    const int cap = clamp_int(config_.max_press_point, 32, 250);
    // An idle byte means the pad is not applying the effect (yet), so this
    // report is judged by the raw mapping.
    const bool idle = (status_byte == kIdleStatus && first_zone_ != 9) || !status_trusted;
    const bool use_status = method() == ActuationMethod::Status && !idle;
    if (changed_) press_raw_ = raw;

    bool press_c;
    bool release_c;
    if (use_status) {
        if (status_weapon_) {
            const int st = trigger_status(status_byte);
            press_c = st >= 2;
            release_c = st == 0;
        } else {
            const int zone = status_byte & 0x0F;
            const int target = std::min(first_zone_ + clamp_int(config_.status_zones, 0, 3), kStatusMaxZone);
            press_c = zone >= target;
            release_c = zone < target && raw + kReleaseMargin <= press_raw_;
        }
        // The trigger must always be able to fire, whatever the pad says.
        if (raw >= cap) press_c = true;
        if (cap_latched_) release_c = raw < cap - kLatchMargin;
    } else {
        press_c = raw >= points_.press;
        release_c = raw < points_.release;
    }

    if (changed_) {
        // A mid-pull change: a game that already sees the trigger down keeps
        // seeing it down while the new effect does not call for a release, so
        // the swap cannot produce a release and a second press.
        pressed_ = was_active_down && !release_c;
        changed_ = false;
    }
    const bool was_pressed = pressed_;
    pressed_ = press_c || (pressed_ && !release_c);
    if (pressed_ && !was_pressed) {
        press_raw_ = raw;
        cap_latched_ = use_status && raw >= cap;
    }
    if (!pressed_) cap_latched_ = false;
    game_down_ = pressed_;
    if (!pressed_) return 0;
    if (config_.pressed_full) return 255;

    const int floor = clamp_int(config_.min_pressed, 1, 255);
    const int from = use_status ? clamp_int(press_raw_, 2, cap) : points_.press;
    const int span = 255 - from;
    if (span <= 0 || raw <= from) return static_cast<std::uint8_t>(floor);
    const long v = floor + static_cast<long>(raw - from) * (255 - floor) / span;
    return static_cast<std::uint8_t>(clamp_int(v, floor, 255));
}

}  // namespace ow2ds
