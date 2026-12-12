#pragma once

#include "ow2ds/trigger_args.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace ow2ds {

// What the game sees of an analog trigger, so that its shot lands where the
// adaptive trigger's click lets go. The game fires once the trigger passes its
// own small threshold, long before a Weapon effect's break; DSX calls the
// fix a trigger threshold. Every number is ours to calibrate with
// `ow2ds_tool trigger-cal` (docs/install.md).
//
// Two ways to find the break. Status: the pad reports, with each input
// report, which zone the trigger motor is in and a status for the active
// effect (core/include/ow2ds/controller_state.h), so the press can follow what
// the mechanism itself did. Raw: the analog value against a mapping of zones
// onto 0-255, used when the status is not wanted or not believable.
enum class ActuationMode : std::uint8_t { Off, Raw, Status };

struct ActuationConfig {
    bool enabled = true;  // [triggers] fire_at_break, the master switch
    ActuationMode mode = ActuationMode::Status;  // [triggers] actuation
    // Raw trigger value (0-255) of the start of zone z is zone_offset +
    // z * zone_width. The default is the fit measured on a real DualSense by
    // the openpuck project (docs/research/triggers.md, zone to raw): a Weapon
    // effect over zones 4-7 reported status 1 from raw about 121 and status 2
    // from about 228. One pad, one source; `ow2ds_tool trigger-cal` measures
    // yours. By this fit zone 8 lies past full travel, which is why the press
    // point is capped.
    float zone_width = 36.0f;
    float zone_offset = -25.0f;
    // Feedback effects (melee) have no break; the raw press sits this far past
    // the zone where the resistance starts. About half a zone.
    int feedback_offset = 18;
    // Status method, effects without a break: press once the reported zone is
    // this many zones past the first resisting zone.
    int status_zones = 1;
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

// How a trigger's value is being produced, for logging.
enum class ActuationMethod : std::uint8_t { Passthrough, Status, Raw };

// The lowest and highest raw value seen with a given status or zone.
struct TravelRange {
    int min = 256;
    int max = -1;
    bool seen() const { return max >= 0; }
    bool operator==(const TravelRange&) const = default;
};

// What a pull of the trigger showed about the zone-to-travel mapping.
struct TravelSummary {
    std::array<TravelRange, 16> by_status{};
    std::array<TravelRange, 16> by_zone{};
    int samples = 0;
};

// "status 0: raw 0-118; status 1: raw 121-227 | zone 4: raw 119-154 ..."
std::string describe_travel(const TravelSummary& summary);

// One trigger. Holds the hysteresis state, so use one per side. Pure: no
// clock, no I/O.
class Actuation {
public:
    // The effect applied to the trigger now. Call whenever it changes; the
    // press state carries over, see report(). The same effect again changes
    // nothing.
    void set_effect(const TriggerArgs& effect, const ActuationConfig& config);
    // The value to report to the game for a reading: the raw trigger value
    // and the pad's status byte for that trigger (status nibble high, zone
    // nibble low; ignored in raw mode). status_trusted false: another effect
    // than this one is on the trigger (a kick of the trigger program), so the
    // byte describes that effect; the report is judged by the raw mapping and
    // left out of the travel summary.
    std::uint8_t report(std::uint8_t raw, std::uint8_t status_byte = 0, bool status_trusted = true);
    // Whether the game was last told the trigger is down.
    bool down() const noexcept { return game_down_; }

    const ActuationPoints& points() const noexcept { return points_; }
    // What drives the value now; Status falls back to Raw while the status
    // byte is not believable.
    ActuationMethod method() const noexcept;
    // Once per effect, when enough of a pull has been seen: raw ranges per
    // status and zone, which is the measured zone mapping.
    std::optional<TravelSummary> take_travel();
    // Everything seen under this effect so far, enough or not.
    const TravelSummary& travel() const noexcept { return travel_; }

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
    TriggerArgs effect_ = TriggerOff{};
    bool has_effect_ = false;
    // Status method data for the current effect.
    bool status_weapon_ = false;  // Weapon: judged by the status nibble
    bool status_zone_ = false;    // Feedback family: judged by the zone nibble
    int first_zone_ = 0;
    int zero_run_ = 0;            // reports under pull whose status byte was 0
    bool implausible_ = false;
    int press_raw_ = 0;           // raw value when the game was told "pressed"
    bool cap_latched_ = false;    // pressed by the safe maximum alone
    TravelSummary travel_;
    int travel_min_ = 256;
    int travel_max_ = -1;
    bool travel_reported_ = false;
    // Whether the effect in force before that change had a break.
    bool was_active_ = false;
};

}  // namespace ow2ds
