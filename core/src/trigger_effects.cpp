// The byte layouts and validation follow Nielk1's "DualSense Trigger Effect
// Factories" (MIT, Copyright (c) 2021-2022 John "Nielk1" Klein):
// https://gist.github.com/Nielk1/6d54cc2c00d2201ccb8c2720ad7538db
#include "ow2ds/trigger_effects.h"

#include <algorithm>
#include <cmath>
#include <variant>

namespace ow2ds {
namespace {

constexpr std::uint8_t kModeOff = 0x05;
constexpr std::uint8_t kModeFeedback = 0x21;
constexpr std::uint8_t kModeWeapon = 0x25;
constexpr std::uint8_t kModeVibration = 0x26;
constexpr int kZones = 10;
constexpr std::uint8_t kMaxStrength = 8;

using Zones = std::array<std::uint8_t, kZones>;

// Feedback and vibration share one layout: a zone mask, then 3 bits of
// strength per zone, with vibration adding its frequency in byte 9.
TriggerEffect pack_zones(std::uint8_t mode, const Zones& strengths, std::uint8_t frequency) {
    std::uint32_t force = 0;
    std::uint16_t active = 0;
    for (int i = 0; i < kZones; ++i) {
        if (strengths[i] == 0) continue;
        force |= static_cast<std::uint32_t>((strengths[i] - 1) & 0x07) << (3 * i);
        active = static_cast<std::uint16_t>(active | (1u << i));
    }
    TriggerEffect e;
    e.bytes = {mode,
               static_cast<std::uint8_t>(active & 0xFF),
               static_cast<std::uint8_t>(active >> 8),
               static_cast<std::uint8_t>(force & 0xFF),
               static_cast<std::uint8_t>((force >> 8) & 0xFF),
               static_cast<std::uint8_t>((force >> 16) & 0xFF),
               static_cast<std::uint8_t>((force >> 24) & 0xFF),
               0,
               0,
               frequency,
               0};
    return e;
}

bool all_zero(const Zones& z) {
    return std::all_of(z.begin(), z.end(), [](std::uint8_t v) { return v == 0; });
}

bool within(const Zones& z) {
    return std::all_of(z.begin(), z.end(), [](std::uint8_t v) { return v <= kMaxStrength; });
}

Zones from_position(std::uint8_t position, std::uint8_t strength) {
    Zones z{};
    for (int i = position; i < kZones; ++i) z[i] = strength;
    return z;
}

std::optional<TriggerEffect> encode(const TriggerOff&) { return trigger_off(); }

std::optional<TriggerEffect> encode(const TriggerFeedback& a) {
    if (a.position > 9 || a.strength > kMaxStrength) return std::nullopt;
    if (a.strength == 0) return trigger_off();
    return pack_zones(kModeFeedback, from_position(a.position, a.strength), 0);
}

std::optional<TriggerEffect> encode(const TriggerWeapon& a) {
    if (a.start < 2 || a.start > 7 || a.end > 8 || a.end <= a.start || a.strength > kMaxStrength) {
        return std::nullopt;
    }
    if (a.strength == 0) return trigger_off();
    const auto zones = static_cast<std::uint16_t>((1u << a.start) | (1u << a.end));
    TriggerEffect e;
    e.bytes = {kModeWeapon,
               static_cast<std::uint8_t>(zones & 0xFF),
               static_cast<std::uint8_t>(zones >> 8),
               static_cast<std::uint8_t>(a.strength - 1),
               0, 0, 0, 0, 0, 0, 0};
    return e;
}

std::optional<TriggerEffect> encode(const TriggerVibration& a) {
    if (a.position > 9 || a.amplitude > kMaxStrength) return std::nullopt;
    if (a.amplitude == 0 || a.frequency == 0) return trigger_off();
    return pack_zones(kModeVibration, from_position(a.position, a.amplitude), a.frequency);
}

std::optional<TriggerEffect> encode(const TriggerMultiFeedback& a) {
    // The reference only masks to 3 bits, which would silently wrap 9 to 0.
    if (!within(a.strengths)) return std::nullopt;
    if (all_zero(a.strengths)) return trigger_off();
    return pack_zones(kModeFeedback, a.strengths, 0);
}

std::optional<TriggerEffect> encode(const TriggerSlope& a) {
    if (a.start_position > 8 || a.end_position > 9 || a.end_position <= a.start_position) {
        return std::nullopt;
    }
    if (a.start_strength < 1 || a.start_strength > kMaxStrength || a.end_strength < 1 ||
        a.end_strength > kMaxStrength) {
        return std::nullopt;
    }
    Zones z{};
    const float slope = 1.0f * (a.end_strength - a.start_strength) / (a.end_position - a.start_position);
    for (int i = a.start_position; i < kZones; ++i) {
        // nearbyint under the default rounding mode ties to even, matching the
        // reference's Math.Round; half-up would differ on exact .5 zones.
        z[i] = i <= a.end_position
                   ? static_cast<std::uint8_t>(std::nearbyint(
                         static_cast<double>(a.start_strength + slope * (i - a.start_position))))
                   : a.end_strength;
    }
    return pack_zones(kModeFeedback, z, 0);
}

std::optional<TriggerEffect> encode(const TriggerMultiVibration& a) {
    if (!within(a.amplitudes)) return std::nullopt;
    if (a.frequency == 0 || all_zero(a.amplitudes)) return trigger_off();
    return pack_zones(kModeVibration, a.amplitudes, a.frequency);
}

std::uint8_t scale_value(std::uint8_t v, float factor) {
    if (v == 0) return 0;
    if (factor <= 0.0f) return 0;
    const long scaled = std::lround(static_cast<float>(v) * factor);
    return static_cast<std::uint8_t>(std::clamp(scaled, 1L, 255L));
}

void scale_zones(Zones& z, float factor) {
    for (auto& v : z) v = scale_value(v, factor);
}

TriggerArgs scale(TriggerOff a, float) { return a; }
TriggerArgs scale(TriggerFeedback a, float f) {
    a.strength = scale_value(a.strength, f);
    return a;
}
TriggerArgs scale(TriggerWeapon a, float f) {
    a.strength = scale_value(a.strength, f);
    return a;
}
TriggerArgs scale(TriggerVibration a, float f) {
    a.amplitude = scale_value(a.amplitude, f);
    return a;
}
TriggerArgs scale(TriggerSlope a, float f) {
    // Slope strengths must stay 1-8, so silencing one means switching it off.
    if (f <= 0.0f) return TriggerOff{};
    a.start_strength = scale_value(a.start_strength, f);
    a.end_strength = scale_value(a.end_strength, f);
    return a;
}
TriggerArgs scale(TriggerMultiFeedback a, float f) {
    scale_zones(a.strengths, f);
    return a;
}
TriggerArgs scale(TriggerMultiVibration a, float f) {
    scale_zones(a.amplitudes, f);
    return a;
}

}  // namespace

TriggerEffect trigger_off() {
    TriggerEffect e;
    e.bytes = {kModeOff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    return e;
}

std::optional<TriggerEffect> encode_trigger(const TriggerArgs& args) {
    return std::visit([](const auto& a) { return encode(a); }, args);
}

TriggerArgs scale_trigger(const TriggerArgs& args, float factor) {
    // NaN fails both comparisons below; treating it as silence is the safe side.
    const float f = (factor >= 1.0f) ? 1.0f : (factor > 0.0f ? factor : 0.0f);
    return std::visit([f](const auto& a) { return scale(a, f); }, args);
}

}  // namespace ow2ds
