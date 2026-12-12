#pragma once

#include <cstdint>

namespace ow2ds {

enum class Connection : std::uint8_t { Usb, Bluetooth };

// Bit flags for ControllerState::buttons.
enum Button : std::uint32_t {
    kSquare = 1u << 0,
    kCross = 1u << 1,
    kCircle = 1u << 2,
    kTriangle = 1u << 3,
    kL1 = 1u << 4,
    kR1 = 1u << 5,
    kL2 = 1u << 6,
    kR2 = 1u << 7,
    kCreate = 1u << 8,
    kOptions = 1u << 9,
    kL3 = 1u << 10,
    kR3 = 1u << 11,
    kPs = 1u << 12,
    kTouchpad = 1u << 13,
    kMute = 1u << 14,
    kDpadUp = 1u << 15,
    kDpadDown = 1u << 16,
    kDpadLeft = 1u << 17,
    kDpadRight = 1u << 18,
};

// The pad reports each trigger's state next to its analog value: the high
// nibble is the effect status (a Weapon effect: 0 before its zone, 1 inside
// it, 2 once snapped; Feedback: 1 under load), the low nibble the zone the
// trigger motor sits in, 0-9, which follows the trigger. 0x09 is idle with no
// effect. Sources: docs/architecture.md, "Trigger status".
constexpr std::uint8_t trigger_status(std::uint8_t byte) { return byte >> 4; }
constexpr std::uint8_t trigger_zone(std::uint8_t byte) { return byte & 0x0F; }

// One decoded DualSense input report. Sticks keep the pad's own convention:
// 0..255 with 0x80 at rest, and Y growing downward.
struct ControllerState {
    std::uint8_t left_x = 0x80;
    std::uint8_t left_y = 0x80;
    std::uint8_t right_x = 0x80;
    std::uint8_t right_y = 0x80;
    std::uint8_t l2 = 0;
    std::uint8_t r2 = 0;
    std::uint32_t buttons = 0;
    // The pad's trigger status bytes as sent, and the byte naming the active
    // effect kinds (R2 low nibble, L2 high: 0 none, 1 feedback, 2 weapon, 3
    // vibration). Diagnostics and actuation only; the game never sees them.
    std::uint8_t l2_status = 0;
    std::uint8_t r2_status = 0;
    std::uint8_t trigger_effects = 0;
    std::uint8_t r2_effect() const { return trigger_effects & 0x0F; }
    std::uint8_t l2_effect() const { return trigger_effects >> 4; }
    std::uint8_t battery_percent = 0;
    bool charging = false;

    bool operator==(const ControllerState&) const = default;
};

}  // namespace ow2ds
