#pragma once

#include "ow2ds/trigger_args.h"

#include <cstdint>

namespace ow2ds {

// What the game sees of an analog trigger, so that its shot lands where the
// adaptive trigger's click lets go. The game fires once the trigger passes its
// own small threshold, long before a Weapon effect's break; DSX calls the
// fix a trigger threshold. Every number is ours to calibrate with
// `ow2ds_tool trigger-cal` (docs/install.md).
struct ActuationConfig {
    bool enabled = true;  // [triggers] fire_at_break
    // Raw trigger value (0-255) of the start of zone z is zone_offset +
    // z * zone_width. The pad splits the travel into ten zones; no source
    // gives the exact raw edges, so the default is an even split of 255.
    float zone_width = 25.5f;
    float zone_offset = 0.0f;
    // Feedback effects (melee) have no break; the press sits this far past the
    // zone where the resistance starts. About half a zone.
    int feedback_offset = 13;
    // Smallest value reported while pressed. XInput's conventional trigger
    // threshold is 30; this clears it with room for the game's own tuning.
    int min_pressed = 64;
    bool pressed_full = false;  // [triggers] pressed_value = full: always 255
    // A press point above this would leave too little travel to fire.
    int max_press_point = 235;

    bool operator==(const ActuationConfig&) const = default;
};

// The thresholds an effect implies, for logging and the calibration tool.
struct ActuationPoints {
    bool active = false;  // false: the raw value passes through
    int press = 0;        // reports pressed from this raw value
    int release = 0;      // reports released below this raw value

    bool operator==(const ActuationPoints&) const = default;
};

ActuationPoints actuation_points(const TriggerArgs& effect, const ActuationConfig& config);

// One trigger. Holds the hysteresis state, so use one per side. Pure: no
// clock, no I/O.
class Actuation {
public:
    // The effect applied to the trigger now. Call whenever it changes; the
    // press state carries over, see report().
    void set_effect(const TriggerArgs& effect, const ActuationConfig& config);
    // The value to report to the game for a raw reading.
    std::uint8_t report(std::uint8_t raw);

    const ActuationPoints& points() const noexcept { return points_; }

private:
    ActuationConfig config_;
    ActuationPoints points_;
    bool pressed_ = false;
    // Set when the effect went away while the trigger was held but the game
    // had been told "released": raw must not reach the game until the finger
    // lifts, or the reload would see a fresh press.
    bool suppress_ = false;
    // Whether the game was last told the trigger is down.
    bool game_down_ = false;
    // Set by set_effect, consumed by the next report: a change mid-pull.
    bool changed_ = false;
    // Whether the effect in force before that change had a break.
    bool was_active_ = false;
};

}  // namespace ow2ds
