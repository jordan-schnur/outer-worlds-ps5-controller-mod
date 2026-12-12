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
// The same from the one setting it reads, for game threads that must not
// copy a whole Config while settings change live.
XInputGamepad to_xinput(const ControllerState& state, bool touchpad_as_back);

struct Rumble {
    std::uint8_t low;   // left, heavy motor
    std::uint8_t high;  // right, light motor
};

Rumble to_rumble(const XInputVibration& vibration, const Config& config);
Rumble to_rumble(const XInputVibration& vibration, bool enabled, float scale);

// XINPUT_BATTERY_INFORMATION's two fields, with the Windows values.
inline constexpr std::uint8_t kXInputBatteryTypeWired = 0x01;
inline constexpr std::uint8_t kXInputBatteryTypeNimh = 0x03;
inline constexpr std::uint8_t kXInputBatteryLevelEmpty = 0x00;
inline constexpr std::uint8_t kXInputBatteryLevelLow = 0x01;
inline constexpr std::uint8_t kXInputBatteryLevelMedium = 0x02;
inline constexpr std::uint8_t kXInputBatteryLevelFull = 0x03;

struct XInputBattery {
    std::uint8_t type;
    std::uint8_t level;
};

// A pad on a cable reports as wired, as an Xbox pad on USB does, so games do
// not warn about a low battery that is charging.
XInputBattery to_xinput_battery(const ControllerState& state, Connection connection);

}  // namespace ow2ds
