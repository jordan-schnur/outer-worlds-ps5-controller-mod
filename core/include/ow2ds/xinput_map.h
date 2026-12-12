#pragma once

#include "ow2ds/config.h"
#include "ow2ds/controller_state.h"

#include <cstdint>

namespace ow2ds {

// Same layout as the Windows XINPUT_GAMEPAD, declared here so core/ stays
// free of Windows headers.
struct XInputGamepad {
    std::uint16_t wButtons;
    std::uint8_t bLeftTrigger;
    std::uint8_t bRightTrigger;
    std::int16_t sThumbLX;
    std::int16_t sThumbLY;
    std::int16_t sThumbRX;
    std::int16_t sThumbRY;
};
static_assert(sizeof(XInputGamepad) == 12, "must match XINPUT_GAMEPAD");

struct XInputVibration {
    std::uint16_t wLeftMotorSpeed;
    std::uint16_t wRightMotorSpeed;
};
static_assert(sizeof(XInputVibration) == 4, "must match XINPUT_VIBRATION");

inline constexpr std::uint16_t kXInputDpadUp = 0x0001;
inline constexpr std::uint16_t kXInputDpadDown = 0x0002;
inline constexpr std::uint16_t kXInputDpadLeft = 0x0004;
inline constexpr std::uint16_t kXInputDpadRight = 0x0008;
inline constexpr std::uint16_t kXInputStart = 0x0010;
inline constexpr std::uint16_t kXInputBack = 0x0020;
inline constexpr std::uint16_t kXInputLeftThumb = 0x0040;
inline constexpr std::uint16_t kXInputRightThumb = 0x0080;
inline constexpr std::uint16_t kXInputLeftShoulder = 0x0100;
inline constexpr std::uint16_t kXInputRightShoulder = 0x0200;
inline constexpr std::uint16_t kXInputA = 0x1000;
inline constexpr std::uint16_t kXInputB = 0x2000;
inline constexpr std::uint16_t kXInputX = 0x4000;
inline constexpr std::uint16_t kXInputY = 0x8000;

XInputGamepad to_xinput(const ControllerState& state, const Config& config);

struct Rumble {
    std::uint8_t low;   // left, heavy motor
    std::uint8_t high;  // right, light motor
};

Rumble to_rumble(const XInputVibration& vibration, const Config& config);

}  // namespace ow2ds
