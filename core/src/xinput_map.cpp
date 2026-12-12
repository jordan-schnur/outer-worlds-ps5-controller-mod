#include "ow2ds/xinput_map.h"

#include <cmath>

namespace ow2ds {
namespace {

// Piecewise so that 0x80 is exactly 0 while both extremes still reach the
// full int16 range; a single linear scale cannot do both with 256 codes.
std::int16_t stick_x(std::uint8_t v) {
    if (v <= 0x80) return static_cast<std::int16_t>((static_cast<int>(v) - 0x80) * 256);
    return static_cast<std::int16_t>((static_cast<int>(v) - 0x80) * 32767 / 127);
}

// The pad's Y grows downward and XInput's upward, so the sign flips.
std::int16_t stick_y(std::uint8_t v) {
    if (v <= 0x80) return static_cast<std::int16_t>((0x80 - static_cast<int>(v)) * 32767 / 128);
    return static_cast<std::int16_t>(-((static_cast<int>(v) - 0x80) * 32768 / 127));
}

std::uint8_t motor(std::uint16_t speed, float scale) {
    if (speed == 0 || !(scale > 0.0f)) return 0;
    // Round, but never let a faint non-zero request vanish.
    int v8 = (static_cast<int>(speed) * 255 + 32767) / 65535;
    if (v8 < 1) v8 = 1;
    double scaled = std::floor(v8 * static_cast<double>(scale) + 0.5);
    if (scaled > 255.0) scaled = 255.0;
    return static_cast<std::uint8_t>(scaled);
}

}  // namespace

XInputGamepad to_xinput(const ControllerState& s, const Config& config) {
    return to_xinput(s, config.touchpad_as_back);
}

XInputGamepad to_xinput(const ControllerState& s, bool touchpad_as_back) {
    struct Pair {
        std::uint32_t from;
        std::uint16_t to;
    };
    static constexpr Pair kMap[] = {
        {kCross, kXInputA},          {kCircle, kXInputB},
        {kSquare, kXInputX},         {kTriangle, kXInputY},
        {kL1, kXInputLeftShoulder},  {kR1, kXInputRightShoulder},
        {kL3, kXInputLeftThumb},     {kR3, kXInputRightThumb},
        {kOptions, kXInputStart},    {kCreate, kXInputBack},
        {kDpadUp, kXInputDpadUp},    {kDpadDown, kXInputDpadDown},
        {kDpadLeft, kXInputDpadLeft}, {kDpadRight, kXInputDpadRight},
    };
    std::uint16_t buttons = 0;
    for (const Pair& p : kMap)
        if (s.buttons & p.from) buttons = static_cast<std::uint16_t>(buttons | p.to);
    if (touchpad_as_back && (s.buttons & kTouchpad))
        buttons = static_cast<std::uint16_t>(buttons | kXInputBack);

    XInputGamepad g{};
    g.wButtons = buttons;
    g.bLeftTrigger = s.l2;
    g.bRightTrigger = s.r2;
    g.sThumbLX = stick_x(s.left_x);
    g.sThumbLY = stick_y(s.left_y);
    g.sThumbRX = stick_x(s.right_x);
    g.sThumbRY = stick_y(s.right_y);
    return g;
}

Rumble to_rumble(const XInputVibration& v, const Config& config) {
    return to_rumble(v, config.rumble_enabled, config.rumble_scale);
}

Rumble to_rumble(const XInputVibration& v, bool enabled, float scale) {
    if (!enabled) return {0, 0};
    return {motor(v.wLeftMotorSpeed, scale), motor(v.wRightMotorSpeed, scale)};
}

XInputBattery to_xinput_battery(const ControllerState& s, Connection connection) {
    if (connection == Connection::Usb) return {kXInputBatteryTypeWired, kXInputBatteryLevelFull};
    std::uint8_t level = kXInputBatteryLevelFull;
    if (s.battery_percent < 10) level = kXInputBatteryLevelEmpty;
    else if (s.battery_percent < 40) level = kXInputBatteryLevelLow;
    else if (s.battery_percent < 70) level = kXInputBatteryLevelMedium;
    return {kXInputBatteryTypeNimh, level};
}

}  // namespace ow2ds
