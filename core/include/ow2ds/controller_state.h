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
    std::uint8_t battery_percent = 0;
    bool charging = false;

    bool operator==(const ControllerState&) const = default;
};

}  // namespace ow2ds
