#include "doctest.h"

#include <limits>
#include <string>
#include <vector>

#include "ow2ds/config.h"
#include "ow2ds/wwise_probe.h"

using namespace ow2ds;
using Names = std::vector<std::string>;

TEST_CASE("wwise probe: bus name lists") {
    CHECK(parse_bus_names("SFX") == Names{"SFX"});
    CHECK(parse_bus_names(" SFX , Master Audio Bus,VO ") == Names{"SFX", "Master Audio Bus", "VO"});
    CHECK(parse_bus_names("") == Names{});
    CHECK(parse_bus_names(",, ,") == Names{});
    CHECK(parse_bus_names("A,A,a") == Names{"A"});  // one bus ID, since IDs ignore case
    // Bounded, since each name takes a preallocated slot.
    std::string many;
    for (int i = 0; i < 100; ++i) many += "B" + std::to_string(i) + ",";
    CHECK(parse_bus_names(many).size() == kMaxProbeBuses);
    CHECK(parse_bus_names(std::string(200, 'x')) == Names{});  // longer than any bus name
}

TEST_CASE("wwise probe: config keys") {
    const Config d;
    CHECK(d.haptics_wwise_probe);
    CHECK(d.haptics_wwise_probe_buses.size() > 10);
    CHECK(d.haptics_wwise_probe_buses.front() == "MasterAudioBus");
    CHECK(parse_config(default_config_text()) == d);
    const Config c = parse_config("[haptics]\nwwise_probe = 0\nwwise_probe_buses = SFX, Music\n");
    CHECK_FALSE(c.haptics_wwise_probe);
    CHECK(c.haptics_wwise_probe_buses == Names{"SFX", "Music"});
    CHECK(parse_config("[haptics]\nwwise_probe_buses = \n").haptics_wwise_probe_buses ==
          d.haptics_wwise_probe_buses);  // an empty list keeps the default
}

TEST_CASE("wwise probe: one compact line of levels") {
    std::vector<BusLevelReport> buses = {
        {"SFX", 0.5f, 0.1f, 94},
        {"Music", 0.0f, 0.0f, 0},
        {"VO", 0.0004f, 0.0001f, 94},
    };
    CHECK(format_bus_levels(buses) == "wwise buses (peak/rms, callbacks): SFX 0.500/0.100 94, VO 0.000/0.000 94");
    for (auto& b : buses) b.callbacks = 0;
    CHECK(format_bus_levels(buses).empty());  // nothing to say
}

TEST_CASE("wwise probe: AKRESULT names") {
    CHECK(std::string(akresult_name(1)) == "AK_Success");
    CHECK(std::string(akresult_name(15)) == "AK_IDNotFound");
    CHECK(std::string(akresult_name(31)) == "AK_InvalidParameter");
    CHECK(std::string(akresult_name(999)) == "unknown");
}

TEST_CASE("wwise probe: audio settings plausibility") {
    CHECK(wwise_settings_plausible(1024, 48000, 48000));
    CHECK(wwise_settings_plausible(512, 44100, 44100));
    CHECK_FALSE(wwise_settings_plausible(1000, 48000, 48000));  // not a power of two
    CHECK_FALSE(wwise_settings_plausible(1024, 48000, 44100));  // disagrees with GetSampleRate
    CHECK_FALSE(wwise_settings_plausible(1024, 0, 0));
    CHECK_FALSE(wwise_settings_plausible(0, 48000, 48000));
    CHECK_FALSE(wwise_settings_plausible(65536, 48000, 48000));
}

TEST_CASE("wwise probe: IDs are 32-bit FNV-1 of the lowercase name") {
    CHECK(wwise_id("") == 0x811c9dc5u);
    CHECK(wwise_id("a") == 0x050c5d7eu);
    CHECK(wwise_id("foobar") == 0x31f0b262u);
    CHECK(wwise_id("FooBar") == wwise_id("foobar"));
}

TEST_CASE("wwise probe: bus meter keeps the loudest frame since the last take") {
    BusMeter m;
    const float peak1[2] = {0.2f, 0.4f};
    const float rms1[2] = {0.1f, 0.05f};
    m.record(peak1, rms1, 2);
    const float peak2[2] = {0.3f, 0.1f};
    const float rms2[2] = {0.2f, 0.0f};
    m.record(peak2, rms2, 2);
    BusMeter::Reading r = m.take();
    CHECK(r.peak == doctest::Approx(0.4f));
    CHECK(r.rms == doctest::Approx(0.2f));
    CHECK(r.callbacks == 2);
    CHECK(r.channels == 2);
    r = m.take();
    CHECK(r.peak == 0.0f);
    CHECK(r.callbacks == 0);
}

TEST_CASE("wwise probe: bus meter ignores what the engine did not give") {
    BusMeter m;
    m.record(nullptr, nullptr, 2);  // flags not honoured: counted, no level
    const float bad[2] = {std::numeric_limits<float>::quiet_NaN(), -1.0f};
    m.record(bad, bad, 2);
    const float huge[1] = {1e9f};
    m.record(huge, huge, 1);
    const float ok[1] = {0.5f};
    m.record(ok, ok, 0);  // no channels: nothing read
    m.record(ok, ok, kMaxMeterChannels + 1);  // implausible channel count
    const BusMeter::Reading r = m.take();
    CHECK(r.callbacks == 5);
    CHECK(r.peak == 0.0f);
    CHECK(r.rms == 0.0f);
}

TEST_CASE("wwise probe: the level line fits one log line") {
    std::vector<BusLevelReport> buses;
    for (std::size_t i = 0; i < kMaxProbeBuses; ++i)
        buses.push_back({"Bus" + std::to_string(i) + std::string(20, 'x'), 0.5f, 0.25f, 94});
    const std::string line = format_bus_levels(buses);
    CHECK(line.size() <= kMaxBusLevelLine);
    CHECK(line.substr(line.size() - 4) == " ...");
}
