#include "doctest.h"

#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "ow2ds/bus_drive.h"
#include "ow2ds/config.h"
#include "ow2ds/settings.h"
#include "ow2ds/wwise_probe.h"

using namespace ow2ds;
using Names = std::vector<std::string>;

namespace {

std::vector<StereoFrame> ones(std::size_t n) { return std::vector<StereoFrame>(n, {1.0f, -1.0f}); }

// One Wwise frame in which the master and the first selected bus called back.
void feed(BusShareReading& r, float selected, float master) {
    r.count = 1;
    r.master = master;
    ++r.master_frames;
    r.selected[0] = selected;
    ++r.selected_frames[0];
}

// Runs `seconds` of 3 kHz frames through `g`, feeding a new Wwise frame every
// 1024/48000 s like the game's engine, and returns the last gain applied.
float run(BusShareGain& g, BusShareReading& r, float selected, float master, double seconds) {
    const int total = static_cast<int>(seconds * kHapticsRate);
    const int per_frame = 64;  // 3000 Hz * 1024 / 48000
    float last = 0.0f;
    for (int done = 0; done < total; done += per_frame) {
        feed(r, selected, master);
        g.update(r);
        std::vector<StereoFrame> f = ones(per_frame);
        g.process(f);
        last = f.back().left;
    }
    return last;
}

}  // namespace

TEST_CASE("bus drive: share of the master") {
    CHECK(bus_share(0.5f, 1.0f) == doctest::Approx(0.5f));
    CHECK(bus_share(0.0f, 1.0f) == 0.0f);
    // A child bus can meter above its parent for a frame; never over 1.
    CHECK(bus_share(1.2f, 1.0f) == doctest::Approx(1.0f));
    // Silence everywhere is no share, not a division by zero.
    CHECK(bus_share(0.0f, 0.0f) == 0.0f);
    CHECK(bus_share(1e-7f, 1e-7f) == 0.0f);
    CHECK(bus_share(std::numeric_limits<float>::quiet_NaN(), 1.0f) == 0.0f);
    CHECK(bus_share(0.5f, std::numeric_limits<float>::infinity()) == 0.0f);
}

TEST_CASE("bus drive: share to gain") {
    BusDriveTuning t;
    t.share_floor = 0.2f;
    t.share_full = 0.6f;
    CHECK(share_to_gain(0.1f, t) == 0.0f);
    CHECK(share_to_gain(0.2f, t) == 0.0f);
    CHECK(share_to_gain(0.4f, t) == doctest::Approx(0.5f));
    CHECK(share_to_gain(0.6f, t) == 1.0f);
    CHECK(share_to_gain(1.0f, t) == 1.0f);
    // A full point at or under the floor is a step at the floor.
    t.share_full = 0.1f;
    CHECK(share_to_gain(0.19f, t) == 0.0f);
    CHECK(share_to_gain(0.21f, t) == 1.0f);
}

TEST_CASE("bus drive: plain mix until the feed is live") {
    BusShareGain g(kHapticsRate, BusDriveTuning{});
    CHECK_FALSE(g.live());
    std::vector<StereoFrame> f = ones(300);
    g.process(f);
    CHECK(f.back().left == doctest::Approx(1.0f));
    CHECK(f.back().right == doctest::Approx(-1.0f));
}

TEST_CASE("bus drive: music alone closes, sound effects open") {
    BusShareGain g(kHapticsRate, BusDriveTuning{});
    BusShareReading r;
    // The game's own numbers, 2026-12-12: music with SFX near silent.
    CHECK(run(g, r, 0.047f, 0.955f, 0.8) < 0.01f);
    CHECK(g.live());
    // Gunfire: SFX close to the master.
    CHECK(run(g, r, 0.8f, 0.95f, 0.1) == doctest::Approx(1.0f).epsilon(0.01));
    // Back to music: the release lets it go within a few hundred ms.
    CHECK(run(g, r, 0.047f, 0.955f, 0.6) < 0.02f);
}

TEST_CASE("bus drive: opens fast, closes slowly") {
    BusDriveTuning t;
    BusShareGain g(kHapticsRate, t);
    BusShareReading r;
    run(g, r, 0.0f, 0.9f, 0.3);
    // One Wwise frame (64 samples, 21 ms) of SFX: well open by its end.
    feed(r, 0.9f, 0.95f);
    g.update(r);
    std::vector<StereoFrame> f = ones(64);
    g.process(f);
    CHECK(f[30].left > 0.9f);  // 10 ms in, with a 2 ms attack
    // Selected drops to nothing: 21 ms later the gain is still most of the way up.
    feed(r, 0.0f, 0.95f);
    g.update(r);
    f = ones(64);
    g.process(f);
    CHECK(f.back().left > 0.7f);
}

TEST_CASE("bus drive: a stalled feed falls back to the plain mix") {
    BusShareGain g(kHapticsRate, BusDriveTuning{});
    BusShareReading r;
    run(g, r, 0.0f, 0.9f, 0.3);
    CHECK(g.live());
    // No new Wwise frame for longer than stale_ms: the gain eases back to 1.
    std::vector<StereoFrame> f = ones(static_cast<std::size_t>(kHapticsRate));
    g.process(f);
    CHECK_FALSE(g.live());
    CHECK(f.back().left == doctest::Approx(1.0f).epsilon(0.01));
    // And it comes back with the feed.
    run(g, r, 0.0f, 0.9f, 0.5);
    CHECK(g.live());
}

TEST_CASE("bus drive: selected buses that never meter leave the plain mix") {
    // The selected names missing after a game update must not silence the
    // haptics: they fall back to the plain mix.
    BusShareGain g(kHapticsRate, BusDriveTuning{});
    BusShareReading r;
    r.count = 1;
    for (int i = 0; i < 40; ++i) {
        r.master = 0.9f;
        ++r.master_frames;
        g.update(r);
        std::vector<StereoFrame> f = ones(64);
        g.process(f);
    }
    CHECK_FALSE(g.live());
    std::vector<StereoFrame> f = ones(64);
    g.process(f);
    CHECK(f.back().left == doctest::Approx(1.0f).epsilon(0.01));
}

TEST_CASE("bus drive: a selected bus that stops metering counts as silent") {
    // Wwise skips the callback of a bus with nothing playing, so its last
    // level must not hold the gain open.
    BusShareGain g(kHapticsRate, BusDriveTuning{});
    BusShareReading r;
    run(g, r, 0.9f, 0.95f, 0.2);
    for (int i = 0; i < 40; ++i) {
        r.master = 0.95f;  // music on; SFX quiet and no longer calling back
        ++r.master_frames;
        g.update(r);
        std::vector<StereoFrame> f = ones(64);
        g.process(f);
    }
    CHECK(g.live());
    std::vector<StereoFrame> f = ones(64);
    g.process(f);
    CHECK(f.back().left < 0.01f);
}

TEST_CASE("bus drive: the loudest of several selected buses") {
    BusShareGain g(kHapticsRate, BusDriveTuning{});
    BusShareReading r;
    r.count = 2;
    float last = 0.0f;
    for (int i = 0; i < 20; ++i) {
        r.master = 0.9f;
        ++r.master_frames;
        r.selected[0] = 0.01f;
        ++r.selected_frames[0];
        r.selected[1] = 0.8f;
        ++r.selected_frames[1];
        g.update(r);
        std::vector<StereoFrame> f = ones(64);
        g.process(f);
        last = f.back().left;
    }
    CHECK(last == doctest::Approx(1.0f).epsilon(0.01));
}

TEST_CASE("bus drive: independent of block size") {
    BusShareGain a(kHapticsRate, BusDriveTuning{});
    BusShareGain b(kHapticsRate, BusDriveTuning{});
    BusShareReading r;
    feed(r, 0.6f, 0.9f);
    a.update(r);
    b.update(r);
    std::vector<StereoFrame> fa = ones(200);
    a.process(fa);
    std::vector<StereoFrame> fb = ones(200);
    for (std::size_t i = 0; i < fb.size(); i += 7) {
        const std::size_t n = std::min<std::size_t>(7, fb.size() - i);
        b.process(std::span<StereoFrame>(fb).subspan(i, n));
    }
    for (std::size_t i = 0; i < fa.size(); ++i) CHECK(fa[i].left == doctest::Approx(fb[i].left));
}

TEST_CASE("bus drive: meter keeps the latest frame and a running count") {
    BusMeter m;
    CHECK(m.frames() == 0);
    CHECK(m.latest_rms() == 0.0f);
    const float peak[2] = {0.5f, 0.6f};
    const float rms1[2] = {0.3f, 0.1f};
    m.record(peak, rms1, 2);
    const float rms2[2] = {0.05f, 0.02f};
    m.record(peak, rms2, 2);
    CHECK(m.latest_rms() == doctest::Approx(0.05f));
    CHECK(m.frames() == 2);
    m.take();  // the probe's log reads do not reset the drive's count
    CHECK(m.frames() == 2);
    CHECK(m.latest_rms() == doctest::Approx(0.05f));
    m.record(nullptr, nullptr, 2);  // no levels given: the latest is silence
    CHECK(m.latest_rms() == 0.0f);
}

TEST_CASE("bus drive: settings") {
    const Config d;
    CHECK(d.haptics_drive == HapticsDrive::Mix);
    CHECK(d.haptics_drive_buses == Names{"SFX", "Impacts"});
    Config c;
    CHECK(assign_setting(c, "haptics.drive", "buses"));
    CHECK(c.haptics_drive == HapticsDrive::Buses);
    CHECK(assign_setting(c, "haptics.drive_buses", "SFX, Foley"));
    CHECK(c.haptics_drive_buses == Names{"SFX", "Foley"});
    CHECK(assign_setting(c, "haptics.drive_share_floor", "0.1"));
    CHECK(c.haptics_bus_drive.share_floor == doctest::Approx(0.1f));
    CHECK(assign_setting(c, "haptics.drive_share_full", "0.7"));
    CHECK(c.haptics_bus_drive.share_full == doctest::Approx(0.7f));
    CHECK(assign_setting(c, "haptics.drive_release_ms", "200"));
    CHECK(c.haptics_bus_drive.release_ms == doctest::Approx(200.0f));
    CHECK_FALSE(assign_setting(c, "haptics.drive", "music"));
    CHECK_FALSE(assign_setting(c, "haptics.drive_share_full", "2"));
}

TEST_CASE("bus drive: probe list includes the drive's buses and the master") {
    Config c;
    c.haptics_drive = HapticsDrive::Buses;
    c.haptics_ui_ticks.enabled = false;
    c.haptics_wwise_probe_buses = {"SFX", "UI"};
    c.haptics_drive_buses = {"Impacts", "sfx"};
    const BusPlan p = plan_buses(c);
    CHECK(p.names == Names{"SFX", "UI", "Impacts", kMasterBus});
    CHECK(p.master == 3);
    CHECK(p.selected == std::vector<std::size_t>{2, 0});
}

TEST_CASE("bus drive: plan without the probe or the drive") {
    Config c;
    c.haptics_wwise_probe = false;
    c.haptics_drive = HapticsDrive::Mix;
    CHECK(plan_buses(c).names.empty());
    c.haptics_drive = HapticsDrive::Buses;
    c.haptics_drive_buses = {"SFX"};
    c.haptics_ui_ticks.enabled = false;
    const BusPlan p = plan_buses(c);
    CHECK(p.names == Names{"SFX", kMasterBus});
    CHECK(p.master == 1);
    CHECK(p.selected == std::vector<std::size_t>{0});
    c.haptics_mode = HapticsMode::Classic;  // nothing captured to shape
    CHECK(plan_buses(c).names.empty());
}

TEST_CASE("bus drive: a selected bus is current for two master frames") {
    // Wwise calls the buses back in an order we do not know, so a selected
    // bus one or two frames behind the master still counts; three is quiet.
    BusDriveTuning t;
    t.attack_ms = 0.0f;
    t.release_ms = 0.0f;
    BusShareGain g(kHapticsRate, t);
    BusShareReading r;
    feed(r, 0.9f, 0.95f);
    g.update(r);
    std::vector<StereoFrame> f = ones(4);
    for (int behind = 1; behind <= 3; ++behind) {
        ++r.master_frames;
        g.update(r);
        f = ones(4);
        g.process(f);
        CHECK(f.back().left == doctest::Approx(behind <= 2 ? 1.0f : 0.0f));
    }
}

TEST_CASE("bus drive: the fall back to the plain mix is a fade, not a step") {
    BusShareGain g(kHapticsRate, BusDriveTuning{});
    BusShareReading r;
    run(g, r, 0.0f, 0.9f, 0.5);
    std::vector<StereoFrame> f = ones(static_cast<std::size_t>(kHapticsRate * 0.26));
    g.process(f);  // just past stale_ms
    CHECK_FALSE(g.live());
    f = ones(15);  // 5 ms later: a 2 ms step would be at 1 by now
    g.process(f);
    CHECK(f.back().left < 0.35f);
}
