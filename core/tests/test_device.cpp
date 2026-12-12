#include "doctest.h"

#include <algorithm>
#include <deque>
#include <vector>

#include "ow2ds/device.h"
#include "ow2ds/protocol.h"
#include "ow2ds/trigger_effects.h"

using namespace ow2ds;
using Bytes = std::vector<std::uint8_t>;

namespace {

constexpr double kStep = Device::kWriteInterval;

struct FakeTransport : IHidTransport {
    explicit FakeTransport(Connection c) : conn(c) {}

    Connection connection() const noexcept override { return conn; }

    ReadResult read(std::span<std::uint8_t> buffer, std::size_t& size, int) noexcept override {
        if (reads.empty()) return ReadResult::Timeout;
        auto [result, bytes] = reads.front();
        reads.pop_front();
        if (result != ReadResult::Data) return result;
        size = std::min(bytes.size(), buffer.size());
        std::copy_n(bytes.begin(), size, buffer.begin());
        return ReadResult::Data;
    }

    bool write(std::span<const std::uint8_t> report) noexcept override {
        if (fail_writes) return false;
        writes.emplace_back(report.begin(), report.end());
        return true;
    }

    void queue(const Bytes& report) { reads.push_back({ReadResult::Data, report}); }

    Connection conn;
    std::deque<std::pair<ReadResult, Bytes>> reads;
    std::vector<Bytes> writes;
    bool fail_writes = false;
};

// A USB input report with the d-pad at rest (hat 8) unless told otherwise.
Bytes usb_input(std::uint8_t left_x, std::uint8_t face_buttons = 0) {
    Bytes r(64, 0);
    r[0] = 0x01;
    r[1] = left_x;
    r[2] = r[3] = r[4] = 0x80;
    r[8] = static_cast<std::uint8_t>(0x08 | face_buttons);
    return r;
}

std::uint8_t bt_sequence(const Bytes& report) { return report[1] >> 4; }

OutputState default_output(const Config& c) {
    OutputState s;
    s.lightbar = c.lightbar_color;
    s.player_leds = c.player_leds;
    return s;
}

Config test_config() {
    Config c;
    c.lightbar_color = Rgb{10, 20, 30};
    c.player_leds = 0x04;
    return c;
}

// Attaches and runs the setup write and the first state write.
void connect(Device& d, FakeTransport& t, double& now) {
    d.attach(t, now);
    d.update(now);
    now += kStep;
    d.update(now);
}

}  // namespace

TEST_CASE("device: parses input and counts packets only on change") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    const std::uint32_t start = d.packet();

    t.queue(usb_input(0x10));
    CHECK(d.poll(5));
    CHECK(d.state().left_x == 0x10);
    CHECK(d.packet() == start + 1);

    t.queue(usb_input(0x10));
    CHECK_FALSE(d.poll(5));
    CHECK(d.packet() == start + 1);

    t.queue(usb_input(0x10, 0x20));  // cross
    CHECK(d.poll(5));
    CHECK((d.state().buttons & kCross) != 0);
    CHECK(d.packet() == start + 2);

    t.queue(Bytes{0x01, 0x02, 0x03});  // too short to be a report
    CHECK_FALSE(d.poll(5));
    CHECK_FALSE(d.poll(5));  // timeout
    CHECK(d.packet() == start + 2);
    CHECK(d.connected());
}

TEST_CASE("device: poll while detached does nothing") {
    Device d(test_config());
    CHECK_FALSE(d.connected());
    CHECK_FALSE(d.poll(5));
}

TEST_CASE("device: a new connection sends the setup report, then the full state") {
    const Config c = test_config();
    for (Connection conn : {Connection::Usb, Connection::Bluetooth}) {
        Device d(c);
        FakeTransport t(conn);
        d.attach(t, 100.0);
        d.update(100.0);
        REQUIRE(t.writes.size() == 1);
        CHECK(t.writes[0] == build_lightbar_setup_report(conn, 0));

        d.update(100.0 + kStep / 2);  // too soon
        CHECK(t.writes.size() == 1);

        d.update(100.0 + kStep);
        REQUIRE(t.writes.size() == 2);
        CHECK(t.writes[1] == build_output_report(conn, default_output(c), 1));

        d.update(100.0 + 5 * kStep);  // nothing changed
        CHECK(t.writes.size() == 2);
    }
}

TEST_CASE("device: Bluetooth sequence numbers roll over 0-15") {
    Device d(test_config());
    FakeTransport t(Connection::Bluetooth);
    double now = 0.0;
    d.attach(t, now);
    for (int i = 0; i < 20; ++i) {
        d.apply(PlayerLedsCommand{static_cast<std::uint8_t>(i % 2 ? 1 : 2)}, now);
        d.update(now);
        now += kStep;
    }
    REQUIRE(t.writes.size() == 20);
    for (std::size_t i = 0; i < t.writes.size(); ++i) CHECK(bt_sequence(t.writes[i]) == i % 16);
}

TEST_CASE("device: writes a changed state at once but never faster than the interval") {
    const Config c = test_config();
    Device d(c);
    FakeTransport t(Connection::Usb);
    double now = 0.0;
    connect(d, t, now);
    REQUIRE(t.writes.size() == 2);

    now += kStep;
    d.set_rumble(Rumble{100, 50}, now);
    d.update(now);
    REQUIRE(t.writes.size() == 3);
    OutputState want = default_output(c);
    want.rumble_low = 100;
    want.rumble_high = 50;
    CHECK(t.writes[2] == build_output_report(Connection::Usb, want, 0));

    d.set_rumble(Rumble{0, 0}, now + 0.001);
    d.update(now + 0.001);
    d.update(now + kStep / 2);
    CHECK(t.writes.size() == 3);  // capped

    d.update(now + kStep);
    REQUIRE(t.writes.size() == 4);
    CHECK(t.writes[3] == build_output_report(Connection::Usb, default_output(c), 0));
}

TEST_CASE("device: trigger commands are scaled, encoded and applied per side") {
    Config c = test_config();
    c.trigger_strength_scale = 0.5f;
    Device d(c);
    const TriggerArgs weapon = TriggerWeapon{2, 5, 8};
    const TriggerEffect scaled = *encode_trigger(scale_trigger(weapon, 0.5f));
    REQUIRE(scaled != trigger_off());

    d.apply(TriggerCommand{TriggerSide::Right, weapon}, 0.0);
    CHECK(d.output_at(0.0).right_trigger == scaled);
    CHECK(d.output_at(0.0).left_trigger == trigger_off());

    d.apply(TriggerCommand{TriggerSide::Both, TriggerFeedback{3, 4}}, 0.0);
    const TriggerEffect fb = *encode_trigger(scale_trigger(TriggerFeedback{3, 4}, 0.5f));
    CHECK(d.output_at(0.0).left_trigger == fb);
    CHECK(d.output_at(0.0).right_trigger == fb);

    d.apply(TriggerCommand{TriggerSide::Left, TriggerOff{}}, 0.0);
    CHECK(d.output_at(0.0).left_trigger == trigger_off());
    CHECK(d.output_at(0.0).right_trigger == fb);
}

TEST_CASE("device: triggers disabled leaves every trigger off") {
    Config c = test_config();
    c.triggers_enabled = false;
    Device d(c);
    d.apply(TriggerCommand{TriggerSide::Both, TriggerWeapon{2, 5, 8}}, 0.0);
    d.apply(TriggerCommand{TriggerSide::Right, TriggerMultiVibration{40, {8, 8, 8, 8, 8, 8, 8, 8, 8, 8}}}, 0.0);
    CHECK(d.output_at(0.0).left_trigger == trigger_off());
    CHECK(d.output_at(0.0).right_trigger == trigger_off());
}

TEST_CASE("device: light bar commands drive the animator from the configured default") {
    const Config c = test_config();
    Device d(c);
    CHECK(d.output_at(0.0).lightbar == c.lightbar_color);

    d.apply(LightbarSolid{Rgb{1, 2, 3}}, 0.0);
    CHECK(d.output_at(0.0).lightbar == Rgb{1, 2, 3});

    d.apply(LightbarCycle{Rgb{255, 0, 0}, Rgb{0, 0, 255}, 2.0f}, 10.0);
    CHECK(d.output_at(10.0).lightbar == Rgb{255, 0, 0});
    CHECK(d.output_at(11.0).lightbar == Rgb{0, 0, 255});

    d.apply(LightbarReset{}, 12.0);
    CHECK(d.output_at(12.0).lightbar == c.lightbar_color);
}

TEST_CASE("device: an animation keeps writing at the capped rate") {
    Device d(test_config());
    FakeTransport t(Connection::Bluetooth);
    double now = 0.0;
    connect(d, t, now);
    d.apply(LightbarRainbow{1.0f}, now);
    const std::size_t before = t.writes.size();

    // One simulated second, polled at 1 kHz.
    for (int ms = 1; ms <= 1000; ++ms) d.update(now + ms / 1000.0);
    const std::size_t written = t.writes.size() - before;
    CHECK(written >= 50);
    CHECK(written <= 61);
}

TEST_CASE("device: player LEDs and mic LED commands") {
    Device d(test_config());
    CHECK(d.output_at(0.0).player_leds == 0x04);
    d.apply(PlayerLedsCommand{0x1F}, 0.0);
    d.apply(MicLedCommand{MicLed::Pulse}, 0.0);
    CHECK(d.output_at(0.0).player_leds == 0x1F);
    CHECK(d.output_at(0.0).mic_led == MicLed::Pulse);
    d.apply(HelloCommand{1}, 0.0);
    CHECK(d.output_at(0.0).player_leds == 0x1F);
}

TEST_CASE("device: reset and client disconnect release triggers and restore the light bar") {
    const Config c = test_config();
    for (int via_disconnect = 0; via_disconnect < 2; ++via_disconnect) {
        Device d(c);
        d.apply(TriggerCommand{TriggerSide::Both, TriggerWeapon{2, 5, 8}}, 0.0);
        d.apply(LightbarRainbow{2.0f}, 0.0);
        d.apply(PlayerLedsCommand{0x11}, 0.0);
        if (via_disconnect) d.client_disconnected(1.0);
        else d.apply(ResetCommand{}, 1.0);
        const OutputState s = d.output_at(1.5);
        CHECK(s.left_trigger == trigger_off());
        CHECK(s.right_trigger == trigger_off());
        CHECK(s.lightbar == c.lightbar_color);
        CHECK(s.player_leds == 0x11);  // not part of reset
    }
}

TEST_CASE("device: shutdown writes triggers released and rumble zero, then stops") {
    const Config c = test_config();
    Device d(c);
    FakeTransport t(Connection::Bluetooth);
    double now = 0.0;
    connect(d, t, now);
    d.apply(TriggerCommand{TriggerSide::Both, TriggerWeapon{2, 5, 8}}, now);
    d.set_rumble(Rumble{200, 200}, now);
    d.apply(LightbarSolid{Rgb{9, 9, 9}}, now);
    d.update(now);  // within the interval, so nothing goes out yet

    const Bytes expected_final = d.final_report();
    const std::size_t before = t.writes.size();
    d.shutdown();
    REQUIRE(t.writes.size() == before + 1);
    const Bytes& last = t.writes.back();
    CHECK(last == expected_final);

    OutputState want = default_output(c);
    want.player_leds = c.player_leds;
    CHECK(last == build_output_report(Connection::Bluetooth, want, bt_sequence(last)));
    CHECK(last[3 + 10] == 0x05);  // right trigger block, Bluetooth common offset 3
    CHECK(last[3 + 21] == 0x05);  // left trigger block

    CHECK_FALSE(d.connected());
    d.update(now + 1.0);
    CHECK(t.writes.size() == before + 1);
    CHECK(d.final_report().empty());
}

TEST_CASE("device: a read failure disconnects without throwing") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    t.reads.push_back({ReadResult::Failed, {}});
    CHECK_FALSE(d.poll(5));
    CHECK_FALSE(d.connected());
}

TEST_CASE("device: a write failure disconnects without throwing") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    t.fail_writes = true;
    d.attach(t, 0.0);
    d.update(0.0);
    CHECK_FALSE(d.connected());
}

TEST_CASE("device: re-attaching to a new transport replays the full state") {
    const Config c = test_config();
    Device d(c);
    FakeTransport first(Connection::Usb);
    double now = 0.0;
    connect(d, first, now);
    d.apply(TriggerCommand{TriggerSide::Left, TriggerFeedback{2, 6}}, now);
    d.apply(LightbarSolid{Rgb{7, 8, 9}}, now);
    first.reads.push_back({ReadResult::Failed, {}});
    d.poll(5);
    REQUIRE_FALSE(d.connected());

    // Commands still land while the pad is away.
    d.apply(PlayerLedsCommand{0x03}, now);

    FakeTransport second(Connection::Bluetooth);
    now += 1.0;
    d.attach(second, now);
    CHECK(d.connected());
    CHECK(d.connection() == Connection::Bluetooth);
    d.update(now);
    now += kStep;
    d.update(now);
    REQUIRE(second.writes.size() == 2);
    CHECK(second.writes[0] == build_lightbar_setup_report(Connection::Bluetooth, bt_sequence(second.writes[0])));

    OutputState want = default_output(c);
    want.left_trigger = *encode_trigger(TriggerFeedback{2, 6});
    want.lightbar = Rgb{7, 8, 9};
    want.player_leds = 0x03;
    CHECK(second.writes[1] ==
          build_output_report(Connection::Bluetooth, want, bt_sequence(second.writes[1])));
}

TEST_CASE("device: re-attach starts from a neutral input state") {
    Device d(test_config());
    FakeTransport first(Connection::Usb);
    d.attach(first, 0.0);
    first.queue(usb_input(0x00, 0x20));
    d.poll(5);
    REQUIRE((d.state().buttons & kCross) != 0);
    const std::uint32_t packet = d.packet();

    FakeTransport second(Connection::Usb);
    d.attach(second, 1.0);
    CHECK(d.state() == ControllerState{});
    CHECK(d.packet() != packet);
}

TEST_CASE("device: rumble holds until changed when no timeout is configured") {
    Device d(test_config());
    d.set_rumble(Rumble{120, 60}, 10.0);
    CHECK(d.output_at(10.0 + 3600.0).rumble_low == 120);
    CHECK(d.output_at(10.0 + 3600.0).rumble_high == 60);
    d.set_rumble(Rumble{0, 0}, 20.0);
    CHECK(d.output_at(20.0).rumble_low == 0);
}

TEST_CASE("device: rumble dead-man timer when a timeout is configured") {
    Config c = test_config();
    c.rumble_timeout_seconds = 3.0f;
    Device d(c);
    d.set_rumble(Rumble{120, 60}, 10.0);
    CHECK(d.output_at(12.99).rumble_low == 120);
    CHECK(d.output_at(13.01).rumble_low == 0);
    CHECK(d.output_at(13.01).rumble_high == 0);

    // A refresh keeps it running.
    d.set_rumble(Rumble{120, 60}, 12.0);
    CHECK(d.output_at(14.99).rumble_high == 60);

    // Zero stops it at once.
    d.set_rumble(Rumble{0, 0}, 13.0);
    CHECK(d.output_at(13.0).rumble_low == 0);
}

TEST_CASE("device: an expired rumble is written as zero") {
    Config c = test_config();
    c.rumble_timeout_seconds = 3.0f;
    Device d(c);
    FakeTransport t(Connection::Usb);
    double now = 0.0;
    connect(d, t, now);
    d.set_rumble(Rumble{50, 50}, now);
    now += kStep;
    d.update(now);
    const std::size_t before = t.writes.size();
    d.update(now + 3.1);
    REQUIRE(t.writes.size() == before + 1);
    CHECK(t.writes.back() == build_output_report(Connection::Usb, default_output(c), 0));
}

TEST_CASE("device: counts reports read, parse failures and writes") {
    Device d(test_config());
    FakeTransport t(Connection::Bluetooth);
    d.attach(t, 0.0);
    CHECK(d.stats() == DeviceStats{});
    CHECK_FALSE(d.last_report());

    Bytes simple(78, 0);  // a short-mode 0x01 report padded to the Bluetooth length
    simple[0] = 0x01;
    t.queue(simple);
    d.poll(5);
    CHECK(d.stats().reports_read == 1);
    CHECK(d.stats().parse_failures == 1);
    REQUIRE(d.last_report());
    CHECK(*d.last_report() == ReportInfo{0x01, 78, false});
    REQUIRE(d.last_failure());
    CHECK(*d.last_failure() == ReportInfo{0x01, 78, false});

    d.poll(5);  // timeout: nothing counted
    CHECK(d.stats().reports_read == 1);

    d.update(0.0);
    d.update(1.0);
    CHECK(d.stats().writes == 2);
    CHECK(d.stats().write_failures == 0);
    t.fail_writes = true;
    d.apply(PlayerLedsCommand{1}, 2.0);
    d.update(2.0);
    CHECK(d.stats().write_failures == 1);
    CHECK_FALSE(d.connected());
}

TEST_CASE("device: a parsed report is recorded as the last report") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    t.queue(usb_input(0x10));
    d.poll(5);
    CHECK(d.stats().reports_read == 1);
    CHECK(d.stats().parse_failures == 0);
    CHECK(*d.last_report() == ReportInfo{0x01, 64, true});
    CHECK_FALSE(d.last_failure());
}

TEST_CASE("device: an empty read is recorded with id 0") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    t.queue(Bytes{});
    d.poll(5);
    CHECK(*d.last_report() == ReportInfo{0x00, 0, false});
}

TEST_CASE("device: report description") {
    CHECK(describe(ReportInfo{0x31, 78, true}) == "id 0x31, 78 bytes, parsed");
    CHECK(describe(ReportInfo{0x01, 10, false}) == "id 0x01, 10 bytes, not parsed");
}

TEST_CASE("device: report diagnostics restart with each connection") {
    Device d(test_config());
    FakeTransport first(Connection::Usb);
    d.attach(first, 0.0);
    first.queue(Bytes{0x05});
    d.poll(5);
    REQUIRE(d.last_report());
    REQUIRE(d.last_failure());

    FakeTransport second(Connection::Usb);
    d.attach(second, 1.0);
    CHECK_FALSE(d.last_report());
    CHECK_FALSE(d.last_failure());
    CHECK(d.stats().reports_read == 1);  // totals keep running
}

TEST_CASE("device: audio haptics clear emulated rumble but keep the request") {
    Device d(test_config());
    d.set_rumble(Rumble{100, 50}, 0.0);
    CHECK_FALSE(d.audio_haptics());
    CHECK(d.output_at(0.0).rumble_low == 100);
    CHECK_FALSE(d.output_at(0.0).audio_haptics);

    d.set_audio_haptics(true);
    const OutputState s = d.output_at(0.0);
    CHECK(s.audio_haptics);
    CHECK(s.rumble_low == 0);
    CHECK(s.rumble_high == 0);
    CHECK(d.effective_rumble(0.0).low == 100);
    CHECK(d.effective_rumble(0.0).high == 50);

    d.set_audio_haptics(false);
    CHECK(d.output_at(0.0).rumble_low == 100);
}

TEST_CASE("device: effective rumble honours the timeout") {
    Config c = test_config();
    c.rumble_timeout_seconds = 2.0f;
    Device d(c);
    d.set_rumble(Rumble{9, 9}, 0.0);
    CHECK(d.effective_rumble(1.0).low == 9);
    CHECK(d.effective_rumble(2.5).low == 0);
}

TEST_CASE("device: the final report restores classic rumble flags") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.set_audio_haptics(true);
    OutputState want = default_output(test_config());
    CHECK(d.final_report() == build_output_report(Connection::Usb, want, 0));
}

TEST_CASE("device: haptics pause, resume, gain, and reset resumes") {
    Device d(test_config());
    CHECK_FALSE(d.haptics_paused());
    CHECK_FALSE(d.haptics_gain_override());
    d.apply(HapticsPauseCommand{true}, 0.0);
    CHECK(d.haptics_paused());
    d.apply(HapticsPauseCommand{false}, 0.0);
    CHECK_FALSE(d.haptics_paused());

    d.apply(HapticsGainCommand{150}, 0.0);
    REQUIRE(d.haptics_gain_override());
    CHECK(*d.haptics_gain_override() == doctest::Approx(1.5f));

    d.apply(HapticsPauseCommand{true}, 0.0);
    d.apply(ResetCommand{}, 1.0);
    CHECK_FALSE(d.haptics_paused());
    CHECK(*d.haptics_gain_override() == doctest::Approx(1.5f));  // reset leaves tuning alone

    d.apply(HapticsPauseCommand{true}, 2.0);
    d.client_disconnected(3.0);
    CHECK_FALSE(d.haptics_paused());  // a client that left cannot keep haptics paused

    // Pausing the audio path never touches the game's rumble.
    d.apply(HapticsPauseCommand{true}, 4.0);
    d.set_rumble(Rumble{10, 20}, 4.0);
    CHECK(d.effective_rumble(4.0).low == 10);
}

// Actuation: the game-facing trigger follows the effect, the raw one stays.
namespace {

Bytes usb_input_r2(std::uint8_t r2) {
    Bytes r = usb_input(0x80);
    r[6] = r2;
    return r;
}

// The even split the raw tests were written for.
Config raw_config() {
    Config c = test_config();
    c.actuation.mode = ActuationMode::Raw;
    c.actuation.zone_width = 25.5f;
    c.actuation.zone_offset = 0.0f;
    c.actuation.feedback_offset = 13;
    return c;
}

Bytes usb_input_r2s(std::uint8_t r2, std::uint8_t r2_status) {
    Bytes r = usb_input_r2(r2);
    r[1 + 41] = r2_status;
    return r;
}

Command pipe_line(const char* text) {
    auto c = parse_command(text);
    REQUIRE(c.has_value());
    return *c;
}

}  // namespace

TEST_CASE("device actuation: the game sees the press at the break, diagnostics see raw") {
    Device d(raw_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);

    t.queue(usb_input_r2(120));
    d.poll(5);
    CHECK(d.raw_state().r2 == 120);
    CHECK(d.state().r2 == 0);
    CHECK(d.right_points() == ActuationPoints{true, 153, 102});

    t.queue(usb_input_r2(160));
    CHECK(d.poll(5));
    CHECK(d.state().r2 >= 64);
}

TEST_CASE("device actuation: raw movement the game cannot see does not bump the packet") {
    Device d(raw_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    t.queue(usb_input_r2(0));
    d.poll(5);  // baseline: the first report differs from the default state
    const std::uint32_t before = d.packet();
    t.queue(usb_input_r2(50));
    CHECK_FALSE(d.poll(5));
    t.queue(usb_input_r2(120));
    CHECK_FALSE(d.poll(5));
    CHECK(d.packet() == before);
}

TEST_CASE("device actuation: left and right are independent") {
    Device d(raw_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    Bytes r = usb_input(0x80);
    r[5] = 120;  // l2, no effect
    r[6] = 120;  // r2
    t.queue(r);
    d.poll(5);
    CHECK(d.state().l2 == 120);
    CHECK(d.state().r2 == 0);
}

TEST_CASE("device actuation: reset releases a held trigger to passthrough without a press") {
    Device d(raw_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    t.queue(usb_input_r2(120));
    d.poll(5);
    d.apply(pipe_line("reset"), 0.0);
    CHECK(d.state().r2 == 0);  // finger still down: the game is not shown a fresh press
    t.queue(usb_input_r2(10));
    d.poll(5);
    CHECK(d.state().r2 == 10);
}

TEST_CASE("device actuation: disabled triggers or fire_at_break off show the raw trigger") {
    Config c = test_config();
    c.triggers_enabled = false;
    Device d(c);
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    t.queue(usb_input_r2(120));
    d.poll(5);
    CHECK(d.state().r2 == 120);

    Config e = raw_config();
    e.actuation.enabled = false;
    Device d2(e);
    FakeTransport t2(Connection::Usb);
    d2.attach(t2, 0.0);
    d2.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    t2.queue(usb_input_r2(120));
    d2.poll(5);
    CHECK(d2.state().r2 == 120);
}

TEST_CASE("device actuation: reconnect starts released") {
    Device d(raw_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    t.queue(usb_input_r2(200));
    d.poll(5);
    CHECK(d.state().r2 > 0);
    d.detach();
    d.attach(t, 1.0);
    CHECK(d.state().r2 == 0);
    CHECK(d.raw_state().r2 == 0);
    CHECK(d.right_points().active);
}

TEST_CASE("device actuation: the status byte decides in status mode, raw stays visible") {
    Device d(test_config());  // defaults: status mode
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    CHECK(d.right_points() == ActuationPoints{true, 191, 119});

    t.queue(usb_input_r2s(200, 0x16));  // raw well into the click, status not snapped
    d.poll(5);
    CHECK(d.raw_state().r2 == 200);
    CHECK(d.raw_state().r2_status == 0x16);
    CHECK(d.state().r2 == 0);
    CHECK(d.state().r2_status == 0);  // the game never sees the status

    t.queue(usb_input_r2s(205, 0x27));  // snapped
    CHECK(d.poll(5));
    CHECK(d.state().r2 >= 64);
    CHECK(d.right_method() == ActuationMethod::Status);
}

TEST_CASE("device actuation: status changes alone do not wake the game") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    t.queue(usb_input_r2s(50, 0x24));
    d.poll(5);
    const std::uint32_t before = d.packet();
    t.queue(usb_input_r2s(50, 0x14));
    CHECK_FALSE(d.poll(5));
    CHECK(d.packet() == before);
}

TEST_CASE("device actuation: travel summary is available once a pull has been seen") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    CHECK_FALSE(d.take_travel(false).has_value());
    for (int v = 0; v <= 255; ++v) {
        t.queue(usb_input_r2s(static_cast<std::uint8_t>(v), static_cast<std::uint8_t>(v < 121 ? 0x04 : 0x15)));
        d.poll(5);
    }
    for (int i = 0; i < 20; ++i) {
        t.queue(usb_input_r2s(255, 0x27));
        d.poll(5);
    }
    const auto left = d.take_travel(true);
    CHECK_FALSE(left.has_value());
    const auto right = d.take_travel(false);
    REQUIRE(right.has_value());
    CHECK(right->by_status[1].min == 121);
}

// Live settings (set_config): every change applies to what the pad shows now.

TEST_CASE("device settings: a new strength re-applies the current trigger effect") {
    Device d(test_config());
    d.apply(TriggerCommand{TriggerSide::Right, TriggerWeapon{2, 5, 8}}, 0.0);
    CHECK(d.output_at(0.0).right_trigger == *encode_trigger(TriggerWeapon{2, 5, 8}));
    Config c = test_config();
    c.trigger_strength_scale = 0.5f;
    d.set_config(c, 1.0);
    CHECK(d.output_at(1.0).right_trigger == *encode_trigger(scale_trigger(TriggerWeapon{2, 5, 8}, 0.5f)));
    CHECK(d.output_at(1.0).left_trigger == trigger_off());
}

TEST_CASE("device settings: resistance and vibration scale separately") {
    Config c = test_config();
    c.trigger_resistance_scale = 0.5f;
    c.trigger_vibration_scale = 0.25f;
    c.trigger_strength_scale = 0.5f;
    Device d(c);
    d.apply(TriggerCommand{TriggerSide::Right, TriggerWeapon{2, 5, 8}}, 0.0);
    d.apply(TriggerCommand{TriggerSide::Left, TriggerVibration{2, 8, 40}}, 0.0);
    CHECK(d.output_at(0.0).right_trigger == *encode_trigger(scale_trigger(TriggerWeapon{2, 5, 8}, 0.25f)));
    CHECK(d.output_at(0.0).left_trigger == *encode_trigger(scale_trigger(TriggerVibration{2, 8, 40}, 0.125f)));
}

TEST_CASE("device settings: the effects switch and the game's toggles release the triggers") {
    for (int which = 0; which < 3; ++which) {
        Config c = test_config();
        Device d(c);
        d.apply(TriggerCommand{TriggerSide::Both, TriggerWeapon{2, 5, 8}}, 0.0);
        d.set_rumble(Rumble{200, 100}, 0.0);
        if (which == 0) c.effects = false;
        if (which == 1) c.game_triggers = false;
        if (which == 2) c.triggers_enabled = false;
        d.set_config(c, 1.0);
        CHECK(d.output_at(1.0).right_trigger == trigger_off());
        CHECK(d.output_at(1.0).left_trigger == trigger_off());
        // With no effect felt, the game must see the raw trigger.
        CHECK(d.right_method() == ActuationMethod::Passthrough);
        CHECK((d.effective_rumble(1.0).low == 0) == (which == 0));
        CHECK(d.haptics_silenced() == (which == 0));
        d.set_config(test_config(), 2.0);
        CHECK(d.output_at(2.0).right_trigger == *encode_trigger(TriggerWeapon{2, 5, 8}));
        CHECK(d.effective_rumble(2.0).low == 200);
        CHECK_FALSE(d.haptics_silenced());
    }
}

TEST_CASE("device settings: the game's rumble toggle silences rumble and haptics") {
    Config c = test_config();
    c.game_rumble = false;
    Device d(c);
    d.set_rumble(Rumble{200, 100}, 0.0);
    CHECK(d.effective_rumble(0.0).low == 0);
    CHECK(d.effective_rumble(0.0).high == 0);
    CHECK(d.haptics_silenced());
}

TEST_CASE("device settings: light bar off, brightness and the game's toggle") {
    Config c = test_config();
    c.lightbar_color = Rgb{200, 100, 51};
    Device d(c);
    c.lightbar_brightness = 0.5f;
    d.set_config(c, 0.0);
    CHECK(d.output_at(0.0).lightbar == Rgb{100, 50, 26});
    d.apply(LightbarSolid{Rgb{255, 255, 255}}, 0.0);
    CHECK(d.output_at(0.0).lightbar == Rgb{128, 128, 128});
    c.lightbar_enabled = false;
    d.set_config(c, 0.0);
    CHECK(d.output_at(0.0).lightbar == Rgb{0, 0, 0});
    c.lightbar_enabled = true;
    c.game_lightbar = false;
    d.set_config(c, 0.0);
    CHECK(d.output_at(0.0).lightbar == Rgb{0, 0, 0});
    // The player LEDs are not the light bar.
    CHECK(d.output_at(0.0).player_leds == c.player_leds);
}

TEST_CASE("device settings: flashing off holds cycles and rainbows still") {
    Config c = test_config();
    c.lightbar_flashing = false;
    Device d(c);
    d.apply(LightbarCycle{Rgb{255, 0, 0}, Rgb{0, 0, 255}, 2.0f}, 10.0);
    CHECK(d.output_at(10.0).lightbar == Rgb{255, 0, 0});
    CHECK(d.output_at(11.0).lightbar == Rgb{255, 0, 0});
    d.apply(LightbarRainbow{1.0f}, 12.0);
    CHECK(d.output_at(12.3).lightbar == c.lightbar_color);
    c.lightbar_flashing = true;
    d.set_config(c, 13.0);
    CHECK_FALSE(d.output_at(12.3).lightbar == c.lightbar_color);
}

TEST_CASE("device settings: the resting colour follows the game unless custom") {
    Config c = test_config();
    Device d(c);
    d.apply(LightbarResting{Rgb{1, 2, 3}}, 0.0);
    CHECK(d.output_at(0.0).lightbar == Rgb{1, 2, 3});
    d.apply(LightbarSolid{Rgb{9, 9, 9}}, 0.0);
    CHECK(d.output_at(0.0).lightbar == Rgb{9, 9, 9});
    d.apply(LightbarReset{}, 1.0);
    CHECK(d.output_at(1.0).lightbar == Rgb{1, 2, 3});
    c.lightbar_resting_custom = true;
    d.set_config(c, 2.0);
    CHECK(d.output_at(2.0).lightbar == c.lightbar_color);
    c.lightbar_color = Rgb{4, 5, 6};
    d.set_config(c, 3.0);
    CHECK(d.output_at(3.0).lightbar == Rgb{4, 5, 6});
    // A state showing is not disturbed by a new resting colour.
    d.apply(LightbarSolid{Rgb{9, 9, 9}}, 4.0);
    c.lightbar_color = Rgb{7, 7, 7};
    d.set_config(c, 4.0);
    CHECK(d.output_at(4.0).lightbar == Rgb{9, 9, 9});
}

TEST_CASE("device settings: player LEDs, rumble timeout and haptics gain apply live") {
    Config c = test_config();
    Device d(c);
    d.apply(HapticsGainCommand{80}, 0.0);
    REQUIRE(d.haptics_gain_override());
    c.player_leds = 0x1F;
    c.rumble_timeout_seconds = 1.0f;
    d.set_config(c, 0.0);
    CHECK(d.output_at(0.0).player_leds == 0x1F);
    CHECK(d.haptics_gain_override());  // gain unchanged: the pipe's value stays
    c.haptics_gain = 1.5f;
    d.set_config(c, 0.0);
    CHECK_FALSE(d.haptics_gain_override());  // a new gain setting replaces the pipe's
    d.set_rumble(Rumble{100, 100}, 0.0);
    CHECK(d.effective_rumble(2.0).low == 0);
}

TEST_CASE("device settings: the final report uses the presented resting colour") {
    Config c = test_config();
    c.lightbar_brightness = 0.0f;
    Device d(c);
    FakeTransport t(Connection::Usb);
    double now = 0.0;
    connect(d, t, now);
    OutputState expected = default_output(c);
    expected.lightbar = Rgb{0, 0, 0};
    CHECK(d.final_report() == build_output_report(Connection::Usb, expected, 0));
}

// The trigger program (trigger_program.h) on top of the actuation.
namespace {

TriggerEffect enc(const TriggerArgs& a) { return *encode_trigger(a); }

// The right trigger block of a written USB output report.
TriggerEffect written_right(const Bytes& report) {
    TriggerEffect e;
    std::copy_n(report.begin() + 1 + 10, 11, e.bytes.begin());
    return e;
}

const TriggerArgs kLightGun = TriggerWeapon{4, 6, 2};
const TriggerArgs kKick = TriggerVibration{4, 5, 40};

}  // namespace

TEST_CASE("device feel: without a triggerfeel line nothing changes") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    t.queue(usb_input_r2s(205, 0x27));
    d.poll(5, 1.0);
    CHECK(d.state().r2 >= 64);
    for (double s : {1.0, 1.02, 1.2, 5.0}) CHECK(d.output_at(s).right_trigger == enc(TriggerWeapon{4, 6, 4}));
}

TEST_CASE("device feel: an automatic kicks while held and stays pressed through the kick") {
    Device d(test_config());  // status mode: the pad's status byte decides
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    d.apply(pipe_line("triggerfeel right automatic 120"), 0.0);
    CHECK(d.output_at(0.5).right_trigger == enc(kLightGun));

    t.queue(usb_input_r2s(205, 0x27));  // snapped: the shot
    CHECK(d.poll(5, 1.0));
    REQUIRE(d.state().r2 >= 64);
    CHECK(d.output_at(1.0).right_trigger == enc(kKick));
    // Under the kick the pad reports the vibration's status, not the click's: a
    // status 0 must not read as "back before the click".
    t.queue(usb_input_r2s(210, 0x04));
    d.poll(5, 1.01);
    CHECK(d.state().r2 >= 64);
    t.queue(usb_input_r2s(150, 0x04));  // backing off, still past the click's start
    d.poll(5, 1.05);
    CHECK(d.state().r2 >= 64);
    CHECK(d.output_at(1.05).right_trigger == trigger_off());  // slack between kicks
    CHECK(d.output_at(1.121).right_trigger == enc(kKick));
    t.queue(usb_input_r2s(100, 0x04));  // below the start zone: released
    d.poll(5, 1.2);
    CHECK(d.state().r2 == 0);
    CHECK(d.output_at(1.2).right_trigger == enc(kLightGun));
}

TEST_CASE("device feel: a release from the Lua mod mid-kick wins at once") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    d.apply(pipe_line("triggerfeel right automatic 120"), 0.0);
    t.queue(usb_input_r2s(205, 0x27));
    d.poll(5, 1.0);
    REQUIRE(d.output_at(1.0).right_trigger == enc(kKick));
    d.apply(pipe_line("trigger right off"), 1.01);  // reload
    CHECK(d.output_at(1.01).right_trigger == trigger_off());
    CHECK(d.output_at(1.13).right_trigger == trigger_off());
}

TEST_CASE("device feel: reset and a disconnect clear the firing description") {
    for (const bool disconnect : {false, true}) {
        Device d(test_config());
        FakeTransport t(Connection::Usb);
        d.attach(t, 0.0);
        d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
        d.apply(pipe_line("triggerfeel right automatic 120"), 0.0);
        if (disconnect) d.client_disconnected(0.1);
        else d.apply(pipe_line("reset"), 0.1);
        d.apply(pipe_line("trigger right weapon 4 6 4"), 0.2);
        CHECK(d.output_at(0.2).right_trigger == enc(TriggerWeapon{4, 6, 4}));
        t.queue(usb_input_r2s(205, 0x27));
        d.poll(5, 1.0);
        CHECK(d.output_at(1.0).right_trigger == enc(TriggerWeapon{4, 6, 4}));
    }
}

TEST_CASE("device feel: triggerfeel off returns the game's effect") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    d.apply(pipe_line("triggerfeel right automatic 50"), 0.0);
    t.queue(usb_input_r2s(205, 0x27));
    d.poll(5, 1.0);
    REQUIRE(d.output_at(1.0).right_trigger != enc(TriggerWeapon{4, 6, 4}));
    d.apply(pipe_line("triggerfeel right off"), 1.01);
    CHECK(d.output_at(1.01).right_trigger == enc(TriggerWeapon{4, 6, 4}));
}

TEST_CASE("device feel: triggers disabled keep the trigger off whatever the description") {
    Config c = test_config();
    c.triggers_enabled = false;
    Device d(c);
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    d.apply(pipe_line("triggerfeel right automatic 120"), 0.0);
    t.queue(usb_input_r2(205));
    d.poll(5, 1.0);
    CHECK(d.output_at(1.0).right_trigger == trigger_off());
}

TEST_CASE("device feel: per-round kicks fit the write rate") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    double now = 0.0;
    connect(d, t, now);
    d.apply(pipe_line("trigger right weapon 4 6 4"), now);
    d.apply(pipe_line("triggerfeel right automatic 100"), now);
    now += kStep;
    d.update(now);
    const double press = 1.0;
    t.queue(usb_input_r2s(205, 0x27));
    d.poll(5, press);
    const std::size_t before = t.writes.size();
    // One second held, the worker ticking every 4 ms as at the USB report rate.
    int kicks = 0;
    TriggerEffect last = written_right(t.writes.back());
    for (now = press; now < press + 1.0; now += 0.004) {
        t.queue(usb_input_r2s(230, 0x04));
        d.poll(5, now);
        d.update(now);
        const TriggerEffect e = written_right(t.writes.back());
        if (e != last && e == enc(kKick)) ++kicks;
        last = e;
    }
    CHECK(kicks == 10);  // one per 100 ms round
    CHECK(t.writes.size() - before <= 21);  // on and off per round, plus the first
    CHECK(d.state().r2 >= 64);
}

TEST_CASE("device feel: reconnect drops the hold") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    d.apply(pipe_line("triggerfeel right automatic 120"), 0.0);
    t.queue(usb_input_r2s(205, 0x27));
    d.poll(5, 1.0);
    d.detach();
    d.attach(t, 1.01);
    CHECK(d.output_at(1.01).right_trigger == enc(kLightGun));
}

TEST_CASE("device feel: a stale status byte just after the kicks stop does not press") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    d.apply(pipe_line("triggerfeel right automatic 120"), 0.0);
    t.queue(usb_input_r2s(205, 0x27));
    d.poll(5, 1.0);
    t.queue(usb_input_r2s(100, 0x04));
    d.poll(5, 1.05);
    REQUIRE(d.state().r2 == 0);
    // The pad has not caught up with the click going back on: its byte still
    // says what the vibration left behind.
    t.queue(usb_input_r2s(101, 0x27));
    d.poll(5, 1.06);
    CHECK(d.state().r2 == 0);
}

TEST_CASE("device feel: per-weapon numbers reach the trigger") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    d.apply(pipe_line("triggerfeel right automatic 150 0 0 3 50 40 2 3 5"), 0.0);
    CHECK(d.output_at(0.5).right_trigger == enc(TriggerWeapon{3, 5, 2}));
    t.queue(usb_input_r2s(205, 0x27));
    d.poll(5, 1.0);
    CHECK(d.output_at(1.0).right_trigger == enc(TriggerVibration{3, 3, 50}));
}

namespace {
double g_clock = 0.0;
double test_clock() { return g_clock; }
}  // namespace

TEST_CASE("device feel: a clocked poll dates the press after the read") {
    Device d(test_config());
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    d.apply(pipe_line("triggerfeel right automatic 120"), 0.0);
    t.queue(usb_input_r2s(205, 0x27));
    g_clock = 2.0;
    d.poll(5, &test_clock);
    CHECK(d.output_at(2.0).right_trigger == enc(kKick));
    CHECK(d.output_at(2.05).right_trigger == trigger_off());
    CHECK(d.output_at(2.121).right_trigger == enc(kKick));
}

TEST_CASE("device feel settings: the DLL switch withholds the program live, either side off wins") {
    Config c = test_config();
    Device d(c);
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    d.apply(pipe_line("triggerfeel right automatic 120"), 0.0);
    REQUIRE(d.output_at(0.5).right_trigger == enc(kLightGun));
    c.trigger_feel = false;
    d.set_config(c, 0.6);
    CHECK(d.output_at(0.6).right_trigger == enc(TriggerWeapon{4, 6, 4}));
    t.queue(usb_input_r2s(205, 0x27));
    d.poll(5, 1.0);
    CHECK(d.output_at(1.0).right_trigger == enc(TriggerWeapon{4, 6, 4}));  // no kick
    t.queue(usb_input_r2s(100, 0x04));
    d.poll(5, 1.2);
    // Back on: the description the pack sent is still there.
    c.trigger_feel = true;
    d.set_config(c, 1.3);
    CHECK(d.output_at(1.3).right_trigger == enc(kLightGun));
    // A triggerfeel line that arrives while the switch is off is kept for later.
    c.trigger_feel = false;
    d.set_config(c, 1.4);
    d.apply(pipe_line("triggerfeel right automatic 150 0 0 3 50 40 2 3 5"), 1.5);
    CHECK(d.output_at(1.5).right_trigger == enc(TriggerWeapon{4, 6, 4}));
    c.trigger_feel = true;
    d.set_config(c, 1.6);
    CHECK(d.output_at(1.6).right_trigger == enc(TriggerWeapon{3, 5, 2}));
}

TEST_CASE("device feel settings: feel_scale and a live strength scale reach what the program adds") {
    Config c = test_config();
    c.trigger_feel_scale = 0.5f;
    Device d(c);
    FakeTransport t(Connection::Usb);
    d.attach(t, 0.0);
    d.apply(pipe_line("trigger right weapon 4 6 4"), 0.0);
    d.apply(pipe_line("triggerfeel right automatic 120"), 0.0);
    t.queue(usb_input_r2s(205, 0x27));
    d.poll(5, 1.0);
    CHECK(d.output_at(1.0).right_trigger == enc(scale_trigger(kKick, 0.5f)));
    t.queue(usb_input_r2s(100, 0x04));
    d.poll(5, 1.2);
    c.trigger_feel_scale = 1.0f;
    c.trigger_strength_scale = 0.25f;
    d.set_config(c, 1.3);
    t.queue(usb_input_r2s(205, 0x27));
    d.poll(5, 2.0);
    CHECK(d.output_at(2.0).right_trigger == enc(scale_trigger(kKick, 0.25f)));
}
