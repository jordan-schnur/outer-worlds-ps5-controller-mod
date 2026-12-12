#include "doctest.h"

#include <string>

#include "ow2ds/command.h"

using namespace ow2ds;

namespace {
template <class T>
const T* as(const std::optional<Command>& c) {
    return c ? std::get_if<T>(&*c) : nullptr;
}
}  // namespace

TEST_CASE("command: hello") {
    auto c = parse_command("hello 1");
    REQUIRE(as<HelloCommand>(c));
    CHECK(as<HelloCommand>(c)->version == 1);
    c = parse_command("hello 0");
    REQUIRE(as<HelloCommand>(c));
    CHECK(as<HelloCommand>(c)->version == 0);
    CHECK_FALSE(parse_command("hello"));
    CHECK_FALSE(parse_command("hello -1"));
    CHECK_FALSE(parse_command("hello 99999999999999999999"));
    CHECK_FALSE(parse_command("hello 4294967297"));  // would wrap to 1 in 32-bit arithmetic
    CHECK(parse_command("hello 2147483647"));
    CHECK_FALSE(parse_command("hello 2147483648"));
    CHECK_FALSE(parse_command("hello 1 2"));
}

TEST_CASE("command: trigger sides") {
    auto l = parse_command("trigger left off");
    auto r = parse_command("trigger right off");
    auto b = parse_command("trigger both off");
    REQUIRE(as<TriggerCommand>(l));
    REQUIRE(as<TriggerCommand>(r));
    REQUIRE(as<TriggerCommand>(b));
    CHECK(as<TriggerCommand>(l)->side == TriggerSide::Left);
    CHECK(as<TriggerCommand>(r)->side == TriggerSide::Right);
    CHECK(as<TriggerCommand>(b)->side == TriggerSide::Both);
    CHECK(as<TriggerCommand>(l)->args == TriggerArgs{TriggerOff{}});
    CHECK_FALSE(parse_command("trigger middle off"));
    CHECK_FALSE(parse_command("trigger off"));
}

TEST_CASE("command: trigger effects") {
    auto c = parse_command("trigger left feedback 3 8");
    REQUIRE(as<TriggerCommand>(c));
    CHECK(as<TriggerCommand>(c)->args == TriggerArgs{TriggerFeedback{3, 8}});

    c = parse_command("trigger right weapon 2 8 4");
    REQUIRE(as<TriggerCommand>(c));
    CHECK(as<TriggerCommand>(c)->args == TriggerArgs{TriggerWeapon{2, 8, 4}});

    c = parse_command("trigger both vibration 9 8 255");
    REQUIRE(as<TriggerCommand>(c));
    CHECK(as<TriggerCommand>(c)->args == TriggerArgs{TriggerVibration{9, 8, 255}});

    c = parse_command("trigger left slope 0 9 1 8");
    REQUIRE(as<TriggerCommand>(c));
    CHECK(as<TriggerCommand>(c)->args == TriggerArgs{TriggerSlope{0, 9, 1, 8}});

    c = parse_command("trigger left multifeedback 0 1 2 3 4 5 6 7 8 0");
    REQUIRE(as<TriggerCommand>(c));
    CHECK(as<TriggerCommand>(c)->args ==
          TriggerArgs{TriggerMultiFeedback{{0, 1, 2, 3, 4, 5, 6, 7, 8, 0}}});

    c = parse_command("trigger right multivibration 40 0 1 2 3 4 5 6 7 8 0");
    REQUIRE(as<TriggerCommand>(c));
    CHECK(as<TriggerCommand>(c)->args ==
          TriggerArgs{TriggerMultiVibration{40, {0, 1, 2, 3, 4, 5, 6, 7, 8, 0}}});
}

TEST_CASE("command: trigger ranges") {
    CHECK_FALSE(parse_command("trigger left feedback 10 1"));
    CHECK_FALSE(parse_command("trigger left feedback 1 9"));
    CHECK_FALSE(parse_command("trigger left weapon 1 5 1"));
    CHECK_FALSE(parse_command("trigger left weapon 8 9 1"));
    CHECK_FALSE(parse_command("trigger left weapon 4 4 1"));
    CHECK_FALSE(parse_command("trigger left weapon 4 9 1"));
    CHECK_FALSE(parse_command("trigger left weapon 4 5 9"));
    CHECK(parse_command("trigger left weapon 7 8 0"));
    CHECK_FALSE(parse_command("trigger left vibration 10 1 1"));
    CHECK_FALSE(parse_command("trigger left vibration 1 9 1"));
    CHECK_FALSE(parse_command("trigger left vibration 1 1 256"));
    CHECK_FALSE(parse_command("trigger left slope 9 9 1 1"));
    CHECK_FALSE(parse_command("trigger left slope 3 3 1 1"));
    CHECK_FALSE(parse_command("trigger left slope 3 10 1 1"));
    CHECK_FALSE(parse_command("trigger left slope 3 4 0 1"));
    CHECK_FALSE(parse_command("trigger left slope 3 4 1 9"));
    CHECK_FALSE(parse_command("trigger left multifeedback 0 0 0 0 0 0 0 0 0 9"));
    CHECK_FALSE(parse_command("trigger left multivibration 256 0 0 0 0 0 0 0 0 0 0"));
    CHECK_FALSE(parse_command("trigger left multivibration 1 0 0 0 0 0 0 0 0 0 9"));
}

TEST_CASE("command: trigger malformed") {
    CHECK_FALSE(parse_command("trigger left feedback 3"));
    CHECK_FALSE(parse_command("trigger left feedback 3 4 5"));
    CHECK_FALSE(parse_command("trigger left off extra"));
    CHECK_FALSE(parse_command("trigger left multifeedback 0 0 0 0 0 0 0 0 0"));
    CHECK_FALSE(parse_command("trigger left multifeedback 0 0 0 0 0 0 0 0 0 0 0"));
    CHECK_FALSE(parse_command("trigger left bogus 1"));
    CHECK_FALSE(parse_command("trigger left feedback a 1"));
    CHECK_FALSE(parse_command("trigger left feedback +3 1"));
    CHECK_FALSE(parse_command("trigger left feedback -3 1"));
    CHECK_FALSE(parse_command("trigger left feedback 0x3 1"));
    CHECK_FALSE(parse_command("trigger left feedback 3.0 1"));
    CHECK_FALSE(parse_command("trigger left feedback 99999999999999999999 1"));
}

TEST_CASE("command: lightbar") {
    auto c = parse_command("lightbar solid 255 0 128");
    REQUIRE(as<LightbarSolid>(c));
    CHECK(as<LightbarSolid>(c)->color == Rgb{255, 0, 128});

    c = parse_command("lightbar cycle 1 2 3 4 5 6 2.5");
    REQUIRE(as<LightbarCycle>(c));
    CHECK(as<LightbarCycle>(c)->first == Rgb{1, 2, 3});
    CHECK(as<LightbarCycle>(c)->second == Rgb{4, 5, 6});
    CHECK(as<LightbarCycle>(c)->seconds == doctest::Approx(2.5));

    c = parse_command("lightbar cycle 0 0 0 255 255 255 3");
    REQUIRE(as<LightbarCycle>(c));
    CHECK(as<LightbarCycle>(c)->seconds == doctest::Approx(3.0));

    c = parse_command("lightbar rainbow 0.25");
    REQUIRE(as<LightbarRainbow>(c));
    CHECK(as<LightbarRainbow>(c)->seconds == doctest::Approx(0.25));

    c = parse_command("lightbar reset");
    CHECK(as<LightbarReset>(c));
}

TEST_CASE("command: lightbar invalid") {
    CHECK_FALSE(parse_command("lightbar solid 256 0 0"));
    CHECK_FALSE(parse_command("lightbar solid 1 2"));
    CHECK_FALSE(parse_command("lightbar solid 1 2 3 4"));
    CHECK_FALSE(parse_command("lightbar solid 1 2 x"));
    CHECK_FALSE(parse_command("lightbar cycle 0 0 0 0 0 0 0"));
    CHECK_FALSE(parse_command("lightbar cycle 0 0 0 0 0 0 0.0"));
    CHECK_FALSE(parse_command("lightbar cycle 0 0 0 0 0 0 -1"));
    CHECK_FALSE(parse_command("lightbar cycle 0 0 0 0 0 256 1"));
    CHECK_FALSE(parse_command("lightbar cycle 0 0 0 0 0 0"));
    CHECK_FALSE(parse_command("lightbar rainbow 0"));
    CHECK_FALSE(parse_command("lightbar rainbow"));
    CHECK_FALSE(parse_command("lightbar rainbow 1e3"));
    CHECK_FALSE(parse_command("lightbar rainbow .5"));
    CHECK_FALSE(parse_command("lightbar rainbow 5."));
    CHECK_FALSE(parse_command("lightbar rainbow 1.2.3"));
    CHECK_FALSE(parse_command("lightbar rainbow inf"));
    CHECK_FALSE(parse_command("lightbar rainbow nan"));
    CHECK_FALSE(parse_command("lightbar rainbow +1"));
    // Overflows double; must not become infinity.
    CHECK_FALSE(parse_command("lightbar rainbow " + std::string(400, '9')));
    CHECK_FALSE(parse_command("lightbar reset now"));
    CHECK_FALSE(parse_command("lightbar blink"));
}

TEST_CASE("command: playerleds, micled, reset") {
    auto c = parse_command("playerleds 31");
    REQUIRE(as<PlayerLedsCommand>(c));
    CHECK(as<PlayerLedsCommand>(c)->mask == 31);
    c = parse_command("playerleds 0");
    REQUIRE(as<PlayerLedsCommand>(c));
    CHECK(as<PlayerLedsCommand>(c)->mask == 0);
    CHECK_FALSE(parse_command("playerleds 32"));
    CHECK_FALSE(parse_command("playerleds"));
    CHECK_FALSE(parse_command("playerleds 1 2"));

    c = parse_command("micled off");
    REQUIRE(as<MicLedCommand>(c));
    CHECK(as<MicLedCommand>(c)->led == MicLed::Off);
    c = parse_command("micled on");
    REQUIRE(as<MicLedCommand>(c));
    CHECK(as<MicLedCommand>(c)->led == MicLed::On);
    c = parse_command("micled pulse");
    REQUIRE(as<MicLedCommand>(c));
    CHECK(as<MicLedCommand>(c)->led == MicLed::Pulse);
    CHECK_FALSE(parse_command("micled blink"));
    CHECK_FALSE(parse_command("micled"));

    CHECK(as<ResetCommand>(parse_command("reset")));
    CHECK_FALSE(parse_command("reset now"));
}

TEST_CASE("command: invalid lines") {
    CHECK_FALSE(parse_command(""));
    CHECK_FALSE(parse_command("\r"));
    CHECK_FALSE(parse_command("bogus"));
    CHECK_FALSE(parse_command("RESET"));
    CHECK_FALSE(parse_command("Trigger left off"));
    CHECK_FALSE(parse_command(" reset"));
    CHECK_FALSE(parse_command("reset "));
    CHECK_FALSE(parse_command("playerleds  1"));
    CHECK_FALSE(parse_command("reset\r\r"));
    CHECK_FALSE(parse_command("reset\n"));
    CHECK_FALSE(parse_command("reset\t"));
    CHECK_FALSE(parse_command(std::string("re\0set", 6)));
    CHECK_FALSE(parse_command("\xff\xfe\x01 garbage \x80"));
    CHECK_FALSE(parse_command(std::string(5000, 'x')));
    CHECK_FALSE(parse_command(std::string(5000, ' ')));
}

TEST_CASE("command: trailing CR tolerated") {
    CHECK(as<ResetCommand>(parse_command("reset\r")));
    auto c = parse_command("trigger left feedback 1 2\r");
    REQUIRE(as<TriggerCommand>(c));
    CHECK(as<TriggerCommand>(c)->args == TriggerArgs{TriggerFeedback{1, 2}});
    CHECK(as<LightbarRainbow>(parse_command("lightbar rainbow 2\r")));
}

TEST_CASE("command: haptics pause, resume and gain") {
    REQUIRE(as<HapticsPauseCommand>(parse_command("haptics pause")));
    CHECK(as<HapticsPauseCommand>(parse_command("haptics pause"))->paused);
    REQUIRE(as<HapticsPauseCommand>(parse_command("haptics resume")));
    CHECK_FALSE(as<HapticsPauseCommand>(parse_command("haptics resume"))->paused);
    REQUIRE(as<HapticsGainCommand>(parse_command("haptics gain 0")));
    CHECK(as<HapticsGainCommand>(parse_command("haptics gain 0"))->percent == 0);
    CHECK(as<HapticsGainCommand>(parse_command("haptics gain 400"))->percent == 400);
    CHECK(as<HapticsGainCommand>(parse_command("haptics gain 75\r"))->percent == 75);
    CHECK_FALSE(parse_command("haptics gain 401"));
    CHECK_FALSE(parse_command("haptics gain -1"));
    CHECK_FALSE(parse_command("haptics gain"));
    CHECK_FALSE(parse_command("haptics gain 50 1"));
    CHECK_FALSE(parse_command("haptics pause now"));
    CHECK_FALSE(parse_command("haptics"));
    CHECK_FALSE(parse_command("haptics stop"));
}

TEST_CASE("command: lightbar resting") {
    auto c = parse_command("lightbar resting 1 2 3");
    REQUIRE(c);
    CHECK(std::get<LightbarResting>(*c) == LightbarResting{Rgb{1, 2, 3}});
    CHECK_FALSE(parse_command("lightbar resting 1 2"));
    CHECK_FALSE(parse_command("lightbar resting 1 2 256"));
}

TEST_CASE("command: triggerfeel") {
    const auto feel = [](std::string_view line) -> std::optional<TriggerFeelCommand> {
        const auto c = parse_command(line);
        if (const auto* f = as<TriggerFeelCommand>(c)) return *f;
        return std::nullopt;
    };
    REQUIRE(feel("triggerfeel right off"));
    CHECK(*feel("triggerfeel right off") == TriggerFeelCommand{TriggerSide::Right, std::nullopt});
    CHECK(*feel("triggerfeel both off") == TriggerFeelCommand{TriggerSide::Both, std::nullopt});
    CHECK(*feel("triggerfeel right automatic 100") ==
          TriggerFeelCommand{TriggerSide::Right, FeelSpec{FeelMode::Automatic, 100, 0, 0}});
    CHECK(*feel("triggerfeel left semiautomatic 0") ==
          TriggerFeelCommand{TriggerSide::Left, FeelSpec{FeelMode::SemiAutomatic, 0, 0, 0}});
    CHECK(*feel("triggerfeel right burst 80 3") ==
          TriggerFeelCommand{TriggerSide::Right, FeelSpec{FeelMode::Burst, 80, 3, 0}});
    CHECK(*feel("triggerfeel right charge 0 0 1500") ==
          TriggerFeelCommand{TriggerSide::Right, FeelSpec{FeelMode::Charge, 0, 0, 1500}});
    CHECK(*feel("triggerfeel right burstcharge 90 3 1200\r") ==
          TriggerFeelCommand{TriggerSide::Right, FeelSpec{FeelMode::BurstCharge, 90, 3, 1200}});
    CHECK(feel("triggerfeel right melee 0")->spec->mode == FeelMode::Melee);
    CHECK(feel("triggerfeel right automatic 10000 20 30000"));

    for (const char* bad :
         {"triggerfeel", "triggerfeel right", "triggerfeel middle off", "triggerfeel right off 1",
          "triggerfeel right automatic", "triggerfeel right Automatic 100", "triggerfeel right fast 100",
          "triggerfeel right automatic 10001", "triggerfeel right burst 80 21",
          "triggerfeel right charge 0 0 30001", "triggerfeel right automatic -1",
          "triggerfeel right automatic 100 3 1000 7", "triggerfeel right automatic 1.5",
          "triggerfeel  right automatic 100",
          "triggerfeel right automatic 100 0 0 9 40 35 4 4 6",
          "triggerfeel right automatic 100 0 0 5 256 35 4 4 6",
          "triggerfeel right automatic 100 0 0 5 40 101 4 4 6",
          "triggerfeel right automatic 100 0 0 5 40 35 9 4 6",
          "triggerfeel right automatic 100 0 0 5 40 35 4 10 6",
          "triggerfeel right automatic 100 0 0 5 40 35 4 4 10",
          "triggerfeel right automatic 100 0 0 5 40 35 4 4"}) {
        CAPTURE(bad);
        CHECK_FALSE(parse_command(bad));
    }
}

TEST_CASE("command: triggerfeel with per-weapon numbers") {
    const auto cmd = parse_command("triggerfeel right burst 75 2 0 4 45 40 3 4 6");
    REQUIRE(cmd);
    const auto* c = std::get_if<TriggerFeelCommand>(&*cmd);
    REQUIRE(c);
    REQUIRE(c->spec);
    const FeelSpec& s = *c->spec;
    CHECK(s.mode == FeelMode::Burst);
    CHECK(s.shot_interval_ms == 75);
    CHECK(s.burst_count == 2);
    CHECK(s.kick_amplitude == 4);
    CHECK(s.kick_frequency == 45);
    CHECK(s.kick_ms == 40);
    CHECK(s.strength == 3);
    CHECK(s.break_start == 4);
    CHECK(s.break_end == 6);
    CHECK(parse_command("triggerfeel right automatic 100 0 0 8 255 100 8 9 9"));
    CHECK(parse_command("triggerfeel right melee 0 0 0 0 0 0 3 0 0"));
}
