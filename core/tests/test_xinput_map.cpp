#include "doctest.h"

#include "ow2ds/config.h"
#include "ow2ds/controller_state.h"
#include "ow2ds/xinput_map.h"

using namespace ow2ds;

namespace {
XInputGamepad map_buttons(std::uint32_t b, Config cfg = {}) {
    ControllerState s;
    s.buttons = b;
    return to_xinput(s, cfg);
}
}  // namespace

TEST_CASE("xinput struct layouts match the Windows ABI") {
    static_assert(sizeof(XInputGamepad) == 12);
    static_assert(sizeof(XInputVibration) == 4);
    CHECK(kXInputDpadUp == 0x0001);
    CHECK(kXInputY == 0x8000);
}

TEST_CASE("xinput face, shoulder, thumb and system buttons map") {
    CHECK(map_buttons(kCross).wButtons == kXInputA);
    CHECK(map_buttons(kCircle).wButtons == kXInputB);
    CHECK(map_buttons(kSquare).wButtons == kXInputX);
    CHECK(map_buttons(kTriangle).wButtons == kXInputY);
    CHECK(map_buttons(kL1).wButtons == kXInputLeftShoulder);
    CHECK(map_buttons(kR1).wButtons == kXInputRightShoulder);
    CHECK(map_buttons(kL3).wButtons == kXInputLeftThumb);
    CHECK(map_buttons(kR3).wButtons == kXInputRightThumb);
    CHECK(map_buttons(kOptions).wButtons == kXInputStart);
    CHECK(map_buttons(kCreate).wButtons == kXInputBack);
    CHECK(map_buttons(kDpadUp).wButtons == kXInputDpadUp);
    CHECK(map_buttons(kDpadDown).wButtons == kXInputDpadDown);
    CHECK(map_buttons(kDpadLeft).wButtons == kXInputDpadLeft);
    CHECK(map_buttons(kDpadRight).wButtons == kXInputDpadRight);
}

TEST_CASE("xinput touchpad click maps to back only when enabled") {
    Config on;
    on.touchpad_as_back = true;
    Config off;
    off.touchpad_as_back = false;
    CHECK(map_buttons(kTouchpad, on).wButtons == kXInputBack);
    CHECK(map_buttons(kTouchpad, off).wButtons == 0);
}

TEST_CASE("xinput PS, mute and digital triggers map to nothing") {
    CHECK(map_buttons(kPs | kMute | kL2 | kR2).wButtons == 0);
}

TEST_CASE("xinput stick conversion hits the endpoints and centre") {
    ControllerState s;
    s.left_x = 0x80;
    CHECK(to_xinput(s, {}).sThumbLX == 0);
    s.left_x = 0;
    CHECK(to_xinput(s, {}).sThumbLX == -32768);
    s.left_x = 255;
    CHECK(to_xinput(s, {}).sThumbLX == 32767);

    s = ControllerState{};
    s.left_y = 0;
    CHECK(to_xinput(s, {}).sThumbLY == 32767);
    s.left_y = 255;
    CHECK(to_xinput(s, {}).sThumbLY == -32768);
    s.left_y = 0x80;
    CHECK(to_xinput(s, {}).sThumbLY == 0);
}

TEST_CASE("xinput right stick uses the same conversion") {
    ControllerState s;
    s.right_x = 0;
    s.right_y = 0;
    auto g = to_xinput(s, {});
    CHECK(g.sThumbRX == -32768);
    CHECK(g.sThumbRY == 32767);
}

TEST_CASE("xinput stick conversion is monotonic") {
    int prev_x = -40000;
    int prev_y = 40000;
    for (int v = 0; v < 256; ++v) {
        ControllerState s;
        s.left_x = static_cast<std::uint8_t>(v);
        s.left_y = static_cast<std::uint8_t>(v);
        auto g = to_xinput(s, {});
        CHECK(g.sThumbLX > prev_x);
        CHECK(g.sThumbLY < prev_y);
        prev_x = g.sThumbLX;
        prev_y = g.sThumbLY;
    }
}

TEST_CASE("xinput triggers pass through") {
    ControllerState s;
    s.l2 = 17;
    s.r2 = 255;
    auto g = to_xinput(s, {});
    CHECK(g.bLeftTrigger == 17);
    CHECK(g.bRightTrigger == 255);
}

TEST_CASE("xinput rumble scales 16-bit speeds to 8-bit") {
    XInputVibration v{65535, 0};
    auto r = to_rumble(v, {});
    CHECK(r.low == 255);
    CHECK(r.high == 0);
    v = {1, 1};
    r = to_rumble(v, {});
    CHECK(r.low == 1);
    CHECK(r.high == 1);
    v = {0x8000, 0};
    CHECK(to_rumble(v, {}).low == 128);
}

TEST_CASE("xinput rumble applies scale with clamping") {
    Config c;
    c.rumble_scale = 0.5f;
    CHECK(to_rumble({65535, 65535}, c).low == 128);
    c.rumble_scale = 2.0f;
    CHECK(to_rumble({0x8000, 65535}, c).low == 255);
    CHECK(to_rumble({0x8000, 65535}, c).high == 255);
    c.rumble_scale = 0.0f;
    CHECK(to_rumble({65535, 65535}, c).low == 0);
}

TEST_CASE("xinput rumble is silent when disabled") {
    Config c;
    c.rumble_enabled = false;
    auto r = to_rumble({65535, 65535}, c);
    CHECK(r.low == 0);
    CHECK(r.high == 0);
}

TEST_CASE("xinput: battery over USB reports wired and full") {
    ControllerState s;
    s.battery_percent = 15;
    const XInputBattery b = to_xinput_battery(s, Connection::Usb);
    CHECK(b.type == kXInputBatteryTypeWired);
    CHECK(b.level == kXInputBatteryLevelFull);
}

TEST_CASE("xinput: battery over Bluetooth reports a rechargeable level") {
    ControllerState s;
    const auto level = [&](std::uint8_t percent) {
        s.battery_percent = percent;
        const XInputBattery b = to_xinput_battery(s, Connection::Bluetooth);
        CHECK(b.type == kXInputBatteryTypeNimh);
        return b.level;
    };
    CHECK(level(5) == kXInputBatteryLevelEmpty);
    CHECK(level(15) == kXInputBatteryLevelLow);
    CHECK(level(35) == kXInputBatteryLevelLow);
    CHECK(level(45) == kXInputBatteryLevelMedium);
    CHECK(level(65) == kXInputBatteryLevelMedium);
    CHECK(level(75) == kXInputBatteryLevelFull);
    CHECK(level(100) == kXInputBatteryLevelFull);
}

TEST_CASE("xinput map: the single-setting overloads match the Config ones") {
    Config c;
    c.rumble_scale = 1.5f;
    c.touchpad_as_back = false;
    const XInputVibration v{30000, 65535};
    CHECK(to_rumble(v, c).low == to_rumble(v, true, 1.5f).low);
    CHECK(to_rumble(v, c).high == to_rumble(v, true, 1.5f).high);
    CHECK(to_rumble(v, false, 1.5f).low == 0);
    ControllerState s{};
    s.buttons = kTouchpad;
    CHECK(to_xinput(s, c).wButtons == to_xinput(s, false).wButtons);
    CHECK(to_xinput(s, true).wButtons == kXInputBack);
}
