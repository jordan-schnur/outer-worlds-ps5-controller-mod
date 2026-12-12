#include "doctest.h"

#include "ow2ds/output_state.h"
#include "ow2ds/controller_state.h"
#include "ow2ds/protocol.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

using namespace ow2ds;

namespace {

// Reports are built by hand here so the parser tests do not depend on the
// builder's layout.
struct Fields {
    std::uint8_t lx = 0x80, ly = 0x80, rx = 0x80, ry = 0x80;
    std::uint8_t l2 = 0, r2 = 0;
    std::uint8_t b0 = 0x08, b1 = 0, b2 = 0;
    std::uint8_t battery = 0;
    std::uint8_t r2_status = 0, l2_status = 0, effects = 0;
};

void fill_common(std::uint8_t* c, const Fields& f) {
    c[0] = f.lx;
    c[1] = f.ly;
    c[2] = f.rx;
    c[3] = f.ry;
    c[4] = f.l2;
    c[5] = f.r2;
    c[7] = f.b0;
    c[8] = f.b1;
    c[9] = f.b2;
    c[41] = f.r2_status;
    c[42] = f.l2_status;
    c[47] = f.effects;
    c[52] = f.battery;
}

std::vector<std::uint8_t> usb_report(const Fields& f) {
    std::vector<std::uint8_t> r(64, 0);
    r[0] = 0x01;
    fill_common(r.data() + 1, f);
    return r;
}

void put_bt_crc(std::vector<std::uint8_t>& r, std::uint8_t seed) {
    const std::uint8_t s[1] = {seed};
    std::uint32_t c = crc32(s);
    c = crc32(std::span<const std::uint8_t>(r.data(), 74), c);
    for (int i = 0; i < 4; ++i) r[74 + i] = static_cast<std::uint8_t>(c >> (8 * i));
}

std::vector<std::uint8_t> bt_report(const Fields& f) {
    std::vector<std::uint8_t> r(78, 0);
    r[0] = 0x31;
    r[1] = 0x01;
    fill_common(r.data() + 2, f);
    put_bt_crc(r, 0xA1);
    return r;
}

bool bt_output_crc_ok(const std::vector<std::uint8_t>& r) {
    std::vector<std::uint8_t> copy = r;
    put_bt_crc(copy, 0xA2);
    return copy == r;
}

}  // namespace

TEST_CASE("protocol crc32 matches the standard check value") {
    const std::array<std::uint8_t, 9> msg{'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(crc32(msg) == 0xCBF43926u);
}

TEST_CASE("protocol crc32 can be continued from a previous value") {
    const std::array<std::uint8_t, 9> msg{'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    const auto head = std::span<const std::uint8_t>(msg).first(4);
    const auto tail = std::span<const std::uint8_t>(msg).subspan(4);
    CHECK(crc32(tail, crc32(head)) == 0xCBF43926u);
}

TEST_CASE("protocol parses sticks, triggers and buttons the same over USB and Bluetooth") {
    Fields f;
    f.lx = 1; f.ly = 2; f.rx = 3; f.ry = 4; f.l2 = 5; f.r2 = 6;
    f.b0 = 0x08 | 0x10 | 0x20 | 0x40 | 0x80;
    f.b1 = 0xFF;
    f.b2 = 0x07;
    f.battery = 0x05;

    const auto usb = parse_input_report(Connection::Usb, usb_report(f));
    const auto bt = parse_input_report(Connection::Bluetooth, bt_report(f));
    REQUIRE(usb.has_value());
    REQUIRE(bt.has_value());
    CHECK(*usb == *bt);

    CHECK(usb->left_x == 1);
    CHECK(usb->left_y == 2);
    CHECK(usb->right_x == 3);
    CHECK(usb->right_y == 4);
    CHECK(usb->l2 == 5);
    CHECK(usb->r2 == 6);
    const std::uint32_t all = kSquare | kCross | kCircle | kTriangle | kL1 | kR1 | kL2 | kR2 |
                              kCreate | kOptions | kL3 | kR3 | kPs | kTouchpad | kMute;
    CHECK(usb->buttons == all);
}

TEST_CASE("protocol parses each button on its own bit") {
    struct Case { int byte; std::uint8_t bit; std::uint32_t flag; };
    const Case cases[] = {
        {0, 0x10, kSquare}, {0, 0x20, kCross}, {0, 0x40, kCircle}, {0, 0x80, kTriangle},
        {1, 0x01, kL1}, {1, 0x02, kR1}, {1, 0x04, kL2}, {1, 0x08, kR2},
        {1, 0x10, kCreate}, {1, 0x20, kOptions}, {1, 0x40, kL3}, {1, 0x80, kR3},
        {2, 0x01, kPs}, {2, 0x02, kTouchpad}, {2, 0x04, kMute},
    };
    for (const Case& c : cases) {
        Fields f;
        f.b0 = 0x08;
        if (c.byte == 0) f.b0 |= c.bit;
        if (c.byte == 1) f.b1 = c.bit;
        if (c.byte == 2) f.b2 = c.bit;
        const auto s = parse_input_report(Connection::Usb, usb_report(f));
        REQUIRE(s.has_value());
        CHECK(s->buttons == c.flag);
    }
}

TEST_CASE("protocol decodes the d-pad hat in all eight directions and neutral") {
    const std::uint32_t expected[9] = {
        kDpadUp,
        kDpadUp | kDpadRight,
        kDpadRight,
        kDpadDown | kDpadRight,
        kDpadDown,
        kDpadDown | kDpadLeft,
        kDpadLeft,
        kDpadUp | kDpadLeft,
        0,
    };
    for (std::uint8_t hat = 0; hat <= 8; ++hat) {
        Fields f;
        f.b0 = hat;
        const auto usb = parse_input_report(Connection::Usb, usb_report(f));
        const auto bt = parse_input_report(Connection::Bluetooth, bt_report(f));
        REQUIRE(usb.has_value());
        REQUIRE(bt.has_value());
        CHECK(usb->buttons == expected[hat]);
        CHECK(bt->buttons == expected[hat]);
    }
}

TEST_CASE("protocol treats out-of-range hat values as neutral") {
    for (std::uint8_t hat = 9; hat <= 15; ++hat) {
        Fields f;
        f.b0 = hat;
        const auto s = parse_input_report(Connection::Usb, usb_report(f));
        REQUIRE(s.has_value());
        CHECK(s->buttons == 0);
    }
}

TEST_CASE("protocol decodes battery level and charging state") {
    auto parse = [](std::uint8_t b) {
        Fields f;
        f.battery = b;
        return *parse_input_report(Connection::Usb, usb_report(f));
    };
    // Both reference drivers read level N as N*10+5 percent, capped at 100.
    CHECK(parse(0x00).battery_percent == 5);
    CHECK(parse(0x03).battery_percent == 35);
    CHECK(parse(0x09).battery_percent == 95);
    CHECK(parse(0x0A).battery_percent == 100);
    CHECK_FALSE(parse(0x03).charging);
    CHECK(parse(0x13).charging);
    CHECK(parse(0x13).battery_percent == 35);
    // Fully charged reports 100 percent and is no longer charging.
    CHECK(parse(0x20).battery_percent == 100);
    CHECK_FALSE(parse(0x20).charging);
}

TEST_CASE("protocol rejects short buffers, unknown ids and bad CRCs") {
    Fields f;
    auto usb = usb_report(f);
    auto bt = bt_report(f);

    CHECK_FALSE(parse_input_report(Connection::Usb, {}).has_value());
    usb.pop_back();
    CHECK_FALSE(parse_input_report(Connection::Usb, usb).has_value());
    bt.pop_back();
    CHECK_FALSE(parse_input_report(Connection::Bluetooth, bt).has_value());

    auto unknown = usb_report(f);
    unknown[0] = 0x77;
    CHECK_FALSE(parse_input_report(Connection::Usb, unknown).has_value());

    // A report id from the other transport is not valid on this one.
    CHECK_FALSE(parse_input_report(Connection::Usb, bt_report(f)).has_value());
    CHECK_FALSE(parse_input_report(Connection::Bluetooth, usb_report(f)).has_value());

    for (std::size_t i : {std::size_t{5}, std::size_t{74}, std::size_t{77}}) {
        auto bad = bt_report(f);
        bad[i] ^= 0x01;
        CHECK_FALSE(parse_input_report(Connection::Bluetooth, bad).has_value());
    }
}

TEST_CASE("protocol rejects the 10-byte Bluetooth simple report without reading past it") {
    // Heap-sized exactly so a sanitizer sees any over-read.
    std::vector<std::uint8_t> simple(10, 0);
    simple[0] = 0x01;
    CHECK_FALSE(parse_input_report(Connection::Bluetooth, simple).has_value());
    CHECK_FALSE(parse_input_report(Connection::Usb, simple).has_value());
}

TEST_CASE("protocol builds a USB output report") {
    OutputState o;
    o.rumble_low = 0x11;
    o.rumble_high = 0x22;
    o.lightbar = Rgb{1, 2, 3};
    o.player_leds = 0x15;
    o.mic_led = MicLed::Pulse;
    for (std::size_t i = 0; i < 11; ++i) {
        o.right_trigger.bytes[i] = static_cast<std::uint8_t>(0x20 + i);
        o.left_trigger.bytes[i] = static_cast<std::uint8_t>(0x40 + i);
    }

    const auto r = build_output_report(Connection::Usb, o, 7);
    REQUIRE(r.size() == 63);
    CHECK(r[0] == 0x02);
    const std::uint8_t* c = r.data() + 1;

    CHECK((c[0] & 0x01) != 0);  // compatible vibration
    CHECK((c[0] & 0x02) != 0);  // haptics select
    CHECK((c[0] & 0x04) != 0);  // right trigger
    CHECK((c[0] & 0x08) != 0);  // left trigger
    CHECK((c[1] & 0x01) != 0);  // mic LED
    CHECK((c[1] & 0x04) != 0);  // light bar
    CHECK((c[1] & 0x10) != 0);  // player LEDs
    CHECK(c[38] == 0);  // improved rumble must stay off alongside compatible vibration

    CHECK(c[2] == 0x22);
    CHECK(c[3] == 0x11);
    CHECK(c[8] == 2);
    for (std::size_t i = 0; i < 11; ++i) {
        CHECK(c[10 + i] == 0x20 + i);
        CHECK(c[21 + i] == 0x40 + i);
    }
    CHECK(c[43] == 0x15);
    CHECK(c[44] == 1);
    CHECK(c[45] == 2);
    CHECK(c[46] == 3);
    CHECK(r[48] == 0);
    CHECK(r[62] == 0);
}

TEST_CASE("protocol maps mic LED modes and masks player LEDs to five bits") {
    OutputState o;
    o.mic_led = MicLed::On;
    o.player_leds = 0xFF;
    auto r = build_output_report(Connection::Usb, o, 0);
    CHECK(r[1 + 8] == 1);
    CHECK(r[1 + 43] == 0x1F);
    o.mic_led = MicLed::Off;
    r = build_output_report(Connection::Usb, o, 0);
    CHECK(r[1 + 8] == 0);
}

TEST_CASE("protocol builds a Bluetooth output report with a valid CRC") {
    OutputState o;
    o.rumble_low = 0x11;
    o.lightbar = Rgb{9, 8, 7};
    o.left_trigger.bytes[0] = 0x21;

    const auto r = build_output_report(Connection::Bluetooth, o, 0x0A);
    REQUIRE(r.size() == 78);
    CHECK(r[0] == 0x31);
    CHECK(r[1] == 0xA0);
    CHECK(r[2] == 0x10);
    CHECK(r[3 + 3] == 0x11);
    CHECK(r[3 + 21] == 0x21);
    CHECK(r[3 + 44] == 9);
    CHECK(r[3 + 46] == 7);
    CHECK(bt_output_crc_ok(r));
}

TEST_CASE("protocol keeps only the low four bits of the Bluetooth sequence") {
    const auto r = build_output_report(Connection::Bluetooth, OutputState{}, 0x1F);
    CHECK(r[1] == 0xF0);
    CHECK(bt_output_crc_ok(r));
}

TEST_CASE("protocol builds the light bar setup report") {
    const auto usb = build_lightbar_setup_report(Connection::Usb, 0);
    REQUIRE(usb.size() == 63);
    CHECK(usb[0] == 0x02);
    CHECK((usb[1 + 38] & 0x02) != 0);
    CHECK(usb[1 + 41] == 0x02);
    // Setup must not also change colour, rumble or triggers.
    CHECK(usb[1 + 0] == 0);
    CHECK(usb[1 + 1] == 0);

    const auto bt = build_lightbar_setup_report(Connection::Bluetooth, 3);
    REQUIRE(bt.size() == 78);
    CHECK(bt[0] == 0x31);
    CHECK(bt[1] == 0x30);
    CHECK(bt[2] == 0x10);
    CHECK((bt[3 + 38] & 0x02) != 0);
    CHECK(bt[3 + 41] == 0x02);
    CHECK(bt_output_crc_ok(bt));
}

TEST_CASE("protocol: audio haptics clear the emulated-rumble flags and keep the rest") {
    OutputState o;
    o.audio_haptics = true;
    for (Connection conn : {Connection::Usb, Connection::Bluetooth}) {
        const auto r = build_output_report(conn, o, 0);
        const std::uint8_t* c = r.data() + (conn == Connection::Usb ? 1 : 3);
        CHECK((c[0] & 0x01) == 0);  // compatible vibration off
        CHECK((c[0] & 0x02) == 0);  // haptics select off
        CHECK((c[0] & 0x04) != 0);  // triggers still valid
        CHECK((c[0] & 0x08) != 0);
        CHECK((c[38] & 0x04) == 0);  // valid_flag2 bit 2 stays clear
        CHECK((c[1] & 0x04) != 0);  // light bar still valid
        if (conn == Connection::Bluetooth) CHECK(bt_output_crc_ok(r));
    }
}

TEST_CASE("protocol: Bluetooth haptics report layout and CRC") {
    std::array<std::int8_t, 64> samples{};
    for (std::size_t i = 0; i < samples.size(); ++i)
        samples[i] = static_cast<std::int8_t>(static_cast<int>(i) - 32);
    const auto r = build_haptics_report_bt(0x13, 0xAB, samples);
    REQUIRE(r.size() == 142);
    CHECK(r[0] == 0x32);
    CHECK(r[1] == 0x30);  // sequence 3 (low four bits) in the high nibble
    CHECK(r[2] == 0x91);
    CHECK(r[3] == 7);
    const std::uint8_t header[] = {0xFE, 0x00, 0x00, 0x00, 0x00, 0xFF};
    for (std::size_t i = 0; i < 6; ++i) CHECK(r[4 + i] == header[i]);
    CHECK(r[10] == 0xAB);  // per-report counter
    CHECK(r[11] == 0x92);
    CHECK(r[12] == 64);
    for (std::size_t i = 0; i < 64; ++i)
        CHECK(static_cast<std::int8_t>(r[13 + i]) == samples[i]);
    for (std::size_t i = 77; i < 138; ++i) CHECK(r[i] == 0);

    const std::array<std::uint8_t, 1> seed{0xA2};
    const std::uint32_t crc = crc32(std::span<const std::uint8_t>(r.data(), 138), crc32(seed));
    const std::uint32_t stored = static_cast<std::uint32_t>(r[138]) |
                                 static_cast<std::uint32_t>(r[139]) << 8 |
                                 static_cast<std::uint32_t>(r[140]) << 16 |
                                 static_cast<std::uint32_t>(r[141]) << 24;
    CHECK(stored == crc);
}

TEST_CASE("protocol parses the trigger status bytes over USB and Bluetooth") {
    // Offsets 41 (R2) and 42 (L2) of the common block, 47 for the effect kinds:
    // DualSense-Windows reads 0x29 and 0x2A, openpuck measured the same on a pad.
    Fields f;
    f.r2_status = 0x27;  // status 2, zone 7
    f.l2_status = 0x19;  // status 1, zone 9
    f.effects = 0x32;    // L2 vibration (3), R2 weapon (2)
    const auto usb = parse_input_report(Connection::Usb, usb_report(f));
    const auto bt = parse_input_report(Connection::Bluetooth, bt_report(f));
    REQUIRE(usb.has_value());
    REQUIRE(bt.has_value());
    CHECK(*usb == *bt);
    CHECK(usb->r2_status == 0x27);
    CHECK(usb->l2_status == 0x19);
    CHECK(trigger_status(usb->r2_status) == 2);
    CHECK(trigger_zone(usb->r2_status) == 7);
    CHECK(trigger_status(usb->l2_status) == 1);
    CHECK(trigger_zone(usb->l2_status) == 9);
    CHECK(usb->r2_effect() == 2);
    CHECK(usb->l2_effect() == 3);
}

TEST_CASE("protocol: trigger status of a pad with no effect is the idle value as sent") {
    Fields f;
    f.r2_status = 0x09;
    f.l2_status = 0x09;
    const auto s = parse_input_report(Connection::Usb, usb_report(f));
    REQUIRE(s.has_value());
    CHECK(s->r2_status == 0x09);
    CHECK(s->r2_effect() == 0);
}
