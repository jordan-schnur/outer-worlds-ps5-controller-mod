#include "doctest.h"

#include <cmath>
#include <vector>

#include "ow2ds/bus_drive.h"
#include "ow2ds/config.h"
#include "ow2ds/settings.h"
#include "ow2ds/ui_ticks.h"

using namespace ow2ds;

namespace {

// Feeds one UI level per master frame; returns how many ticks fired.
int ticks(UiTickDetector& d, const std::vector<float>& levels, std::uint32_t& master) {
    int n = 0;
    for (float v : levels) n += d.on_frame(v, ++master) ? 1 : 0;
    return n;
}

std::vector<float> repeat(float v, int frames) { return std::vector<float>(frames, v); }

}  // namespace

TEST_CASE("ui ticks: a click out of silence ticks once") {
    UiTickDetector d(UiTickTuning{});
    std::uint32_t master = 0;
    CHECK(ticks(d, repeat(0.0f, 20), master) == 0);
    // A menu click: peak 0.2 for two frames, then quiet.
    CHECK(ticks(d, {0.2f, 0.15f, 0.0f, 0.0f}, master) == 1);
}

TEST_CASE("ui ticks: under the threshold nothing ticks") {
    UiTickTuning t;
    t.threshold = 0.05f;
    UiTickDetector d(t);
    std::uint32_t master = 0;
    CHECK(ticks(d, {0.0f, 0.0f, 0.04f, 0.0f, 0.0f, 0.03f}, master) == 0);
}

TEST_CASE("ui ticks: steady menu sound does not tick") {
    // Menu music or a looping ambience on the UI bus: after its start, a
    // level that stays put, or wobbles a few dB, never ticks.
    UiTickDetector d(UiTickTuning{});
    std::uint32_t master = 0;
    ticks(d, repeat(0.0f, 10), master);
    std::vector<float> loop;
    for (int i = 0; i < 47 * 20; ++i) loop.push_back(0.2f * (1.0f + 0.3f * std::sin(i * 0.7f)));
    const int n = ticks(d, loop, master);
    CHECK(n <= 1);  // at most its start
}

TEST_CASE("ui ticks: a click over steady menu sound still ticks if it stands out") {
    UiTickDetector d(UiTickTuning{});
    std::uint32_t master = 0;
    ticks(d, repeat(0.03f, 200), master);
    CHECK(ticks(d, {0.25f, 0.03f, 0.03f}, master) == 1);
}

TEST_CASE("ui ticks: rapid clicks tick each, but not faster than the minimum gap") {
    UiTickTuning t;
    t.min_interval_ms = 60.0f;  // about 3 Wwise frames
    UiTickDetector d(t);
    std::uint32_t master = 0;
    ticks(d, repeat(0.0f, 10), master);
    // Clicks 4 frames apart (85 ms): each ticks.
    std::vector<float> scroll;
    for (int i = 0; i < 5; ++i) scroll.insert(scroll.end(), {0.2f, 0.0f, 0.0f, 0.0f});
    CHECK(ticks(d, scroll, master) == 5);
    // Clicks 2 frames apart (43 ms): every other one.
    std::vector<float> fast;
    for (int i = 0; i < 6; ++i) fast.insert(fast.end(), {0.2f, 0.0f});
    CHECK(ticks(d, fast, master) == 3);
}

TEST_CASE("ui ticks: a quiet gap with no UI callbacks lets the next click through") {
    // Wwise stops calling back an idle bus, so the detector sees a jump in
    // the master frame count; its average must decay over the gap, not stay
    // at the last loud level.
    UiTickDetector d(UiTickTuning{});
    std::uint32_t master = 0;
    ticks(d, repeat(0.3f, 100), master);
    master += 200;  // four seconds without a UI callback
    CHECK(d.on_frame(0.2f, ++master));
}

TEST_CASE("ui ticks: the tick is short, light and smooth") {
    UiTickTuning t;
    t.gain = 0.25f;
    TickSynth s(kHapticsRate, t);
    CHECK(s.next() == 0.0f);
    s.trigger();
    std::vector<float> out;
    for (int i = 0; i < 300; ++i) out.push_back(s.next());
    float peak = 0.0f;
    int last_nonzero = -1;
    for (int i = 0; i < static_cast<int>(out.size()); ++i) {
        peak = std::max(peak, std::fabs(out[i]));
        if (out[i] != 0.0f) last_nonzero = i;
    }
    CHECK(peak <= 0.25f + 1e-6f);
    CHECK(peak > 0.2f);
    // 12 ms at 3 kHz is 36 samples; nothing after it.
    CHECK(last_nonzero < 40);
    CHECK(last_nonzero > 30);
    // Starts and ends near zero: no click from a step.
    CHECK(std::fabs(out[0]) < 0.05f);
    CHECK(std::fabs(out[last_nonzero]) < 0.05f);
}

TEST_CASE("ui ticks: a new tick restarts rather than stacks") {
    UiTickTuning t;
    t.gain = 0.25f;
    TickSynth s(kHapticsRate, t);
    s.trigger();
    for (int i = 0; i < 10; ++i) s.next();
    s.trigger();
    float peak = 0.0f;
    for (int i = 0; i < 100; ++i) peak = std::max(peak, std::fabs(s.next()));
    CHECK(peak <= 0.25f + 1e-6f);
}

TEST_CASE("ui ticks: settings") {
    const Config d;
    CHECK(d.haptics_ui_ticks.enabled);
    Config c;
    CHECK(assign_setting(c, "haptics.ui_ticks", "off"));
    CHECK_FALSE(c.haptics_ui_ticks.enabled);
    CHECK(assign_setting(c, "haptics.ui_tick_gain", "0.4"));
    CHECK(c.haptics_ui_ticks.gain == doctest::Approx(0.4f));
    CHECK(assign_setting(c, "haptics.ui_tick_threshold", "0.1"));
    CHECK(c.haptics_ui_ticks.threshold == doctest::Approx(0.1f));
    CHECK(assign_setting(c, "haptics.ui_tick_rise_db", "12"));
    CHECK(c.haptics_ui_ticks.rise_db == doctest::Approx(12.0f));
    CHECK_FALSE(assign_setting(c, "haptics.ui_tick_gain", "3"));
}

TEST_CASE("ui ticks: the UI bus is in the plan with drive = buses") {
    Config c;
    c.haptics_wwise_probe = false;
    c.haptics_drive = HapticsDrive::Buses;
    c.haptics_drive_buses = {"SFX"};
    BusPlan p = plan_buses(c);
    CHECK(p.names == std::vector<std::string>{"SFX", kMasterBus, kUiBus});
    CHECK(p.ui == 2);
    c.haptics_ui_ticks.enabled = false;
    p = plan_buses(c);
    CHECK(p.ui == static_cast<std::size_t>(-1));
    CHECK(p.names.size() == 2);
}

TEST_CASE("ui ticks: the meter keeps the latest peak") {
    BusMeter m;
    const float peak[2] = {0.1f, 0.3f};
    const float rms[2] = {0.05f, 0.05f};
    m.record(peak, rms, 2);
    CHECK(m.latest_peak() == doctest::Approx(0.3f));
    m.record(nullptr, nullptr, 2);
    CHECK(m.latest_peak() == 0.0f);
}
