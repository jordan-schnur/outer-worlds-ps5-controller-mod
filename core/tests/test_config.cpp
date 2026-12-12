#include "doctest.h"

#include "ow2ds/config.h"

#include <string>

using namespace ow2ds;

TEST_CASE("config empty input gives defaults") {
    CHECK(parse_config("") == Config{});
}

TEST_CASE("config default text round-trips to defaults") {
    CHECK(parse_config(default_config_text()) == Config{});
    CHECK(default_config_text().find(';') != std::string::npos);
}

TEST_CASE("config parses every key") {
    Config c = parse_config(
        "[general]\nenabled = no\nlog = off\n"
        "[input]\nslot = 2\ntouchpad_as_back = 0\n"
        "[rumble]\nenabled = false\nscale = 1.5\n"
        "[lightbar]\ncolor = 255, 0 ,16\nplayer_leds = 31\n"
        "[triggers]\nenabled = no\nstrength_scale = 0.25\n");
    CHECK_FALSE(c.enabled);
    CHECK_FALSE(c.log);
    CHECK(c.slot == 2);
    CHECK_FALSE(c.touchpad_as_back);
    CHECK_FALSE(c.rumble_enabled);
    CHECK(c.rumble_scale == doctest::Approx(1.5f));
    CHECK(c.lightbar_color == Rgb{255, 0, 16});
    CHECK(c.player_leds == 31);
    CHECK_FALSE(c.triggers_enabled);
    CHECK(c.trigger_strength_scale == doctest::Approx(0.25f));
}

TEST_CASE("config slot accepts auto") {
    CHECK(parse_config("[input]\nslot = 3\n").slot == 3);
    CHECK(parse_config("[input]\nslot = AUTO\n").slot == -1);
}

TEST_CASE("config boolean spellings") {
    for (const char* t : {"1", "true", "yes", "on", "TRUE", "On"}) {
        Config c = parse_config(std::string("[general]\nenabled=0\n[general]\nenabled=") + t);
        CHECK(c.enabled);
    }
    for (const char* t : {"0", "false", "no", "off", "No"})
        CHECK_FALSE(parse_config(std::string("[general]\nenabled=") + t).enabled);
}

TEST_CASE("config comments, case, whitespace and CRLF") {
    Config c = parse_config(
        "; leading comment\r\n# another\r\n\r\n"
        "  [ RUMBLE ]  \r\n"
        "  Scale   =   0.5   ; trailing\r\n"
        "ENABLED = off # trailing\r\n");
    CHECK(c.rumble_scale == doctest::Approx(0.5f));
    CHECK_FALSE(c.rumble_enabled);
}

TEST_CASE("config rejects out-of-range values instead of clamping") {
    CHECK(parse_config("[input]\nslot = 4\n").slot == -1);
    CHECK(parse_config("[input]\nslot = -1\n").slot == -1);
    CHECK(parse_config("[rumble]\nscale = 2.5\n").rumble_scale == 1.0f);
    CHECK(parse_config("[rumble]\nscale = -0.5\n").rumble_scale == 1.0f);
    CHECK(parse_config("[triggers]\nstrength_scale = 1.5\n").trigger_strength_scale == 1.0f);
    CHECK(parse_config("[lightbar]\nplayer_leds = 32\n").player_leds == 0);
    CHECK(parse_config("[lightbar]\ncolor = 256,0,0\n").lightbar_color == Rgb{0, 0, 255});
    CHECK(parse_config("[lightbar]\ncolor = -1,0,0\n").lightbar_color == Rgb{0, 0, 255});
}

TEST_CASE("config rejects malformed values") {
    CHECK(parse_config("[rumble]\nscale = abc\n").rumble_scale == 1.0f);
    CHECK(parse_config("[rumble]\nscale = 1.\n.5\n").rumble_scale == 1.0f);
    CHECK(parse_config("[rumble]\nscale = 1e0\n").rumble_scale == 1.0f);
    CHECK(parse_config("[rumble]\nscale = \n").rumble_scale == 1.0f);
    CHECK(parse_config("[general]\nenabled = maybe\n").enabled);
    CHECK(parse_config("[lightbar]\ncolor = 1,2\n").lightbar_color == Rgb{0, 0, 255});
    CHECK(parse_config("[lightbar]\ncolor = 1,2,3,4\n").lightbar_color == Rgb{0, 0, 255});
    CHECK(parse_config("[input]\nslot = 1x\n").slot == -1);
    CHECK(parse_config("no equals sign here\n[").enabled);
}

TEST_CASE("config one bad key does not disturb the others") {
    Config c = parse_config("[rumble]\nscale = 9\nenabled = no\n");
    CHECK(c.rumble_scale == 1.0f);
    CHECK_FALSE(c.rumble_enabled);
}

TEST_CASE("config ignores unknown sections and keys, and keys in the wrong section") {
    Config c = parse_config("[bogus]\nenabled = no\n[general]\nwat = 1\nscale = 2\n");
    CHECK(c == Config{});
}

TEST_CASE("config survives binary garbage") {
    std::string junk;
    for (int i = 0; i < 4096; ++i) junk.push_back(static_cast<char>((i * 131 + 7) & 0xFF));
    junk += std::string("\0[general]\0enabled=\0", 20);
    CHECK_NOTHROW(parse_config(junk));
    CHECK(parse_config(std::string(1000, '[')) == Config{});
    CHECK(parse_config(std::string(1000, '=')) == Config{});
}

TEST_CASE("config: rumble timeout_seconds") {
    CHECK(Config{}.rumble_timeout_seconds == 0.0f);
    CHECK(parse_config("[rumble]\ntimeout_seconds = 2.5\n").rumble_timeout_seconds ==
          doctest::Approx(2.5f));
    CHECK(parse_config("[rumble]\ntimeout_seconds = 60\n").rumble_timeout_seconds == 60.0f);
    CHECK(parse_config("[rumble]\ntimeout_seconds = 0\n").rumble_timeout_seconds == 0.0f);
    CHECK(parse_config("[rumble]\ntimeout_seconds = 60.5\n").rumble_timeout_seconds == 0.0f);
    CHECK(parse_config("[rumble]\ntimeout_seconds = -1\n").rumble_timeout_seconds == 0.0f);
    CHECK(parse_config("[triggers]\ntimeout_seconds = 5\n").rumble_timeout_seconds == 0.0f);
    CHECK(default_config_text().find("timeout_seconds = 0") != std::string::npos);
}

TEST_CASE("config: haptics defaults") {
    const Config c;
    CHECK(c.haptics_mode == HapticsMode::Audio);
    CHECK(c.haptics_gain == 1.0f);
    CHECK(c.haptics_lowpass_hz == 200.0f);
    CHECK(c.haptics_rumble_mix == 1.0f);
    CHECK(c.haptics_source == HapticsSource::Process);
    CHECK(c.haptics_rumble_low_hz == 70.0f);
    CHECK(c.haptics_rumble_high_hz == 180.0f);
    CHECK(parse_config(default_config_text()) == c);
    const std::string text = default_config_text();
    CHECK(text.find("[haptics]") != std::string::npos);
    CHECK(text.find("mode = audio") != std::string::npos);
    CHECK(text.find("source = process") != std::string::npos);
}

TEST_CASE("config: haptics keys") {
    const Config c = parse_config(
        "[haptics]\nmode = classic\ngain = 2.5\nlowpass_hz = 160\nrumble_mix = 0.5\n"
        "source = endpoint\nrumble_low_hz = 60\nrumble_high_hz = 200\n");
    CHECK(c.haptics_mode == HapticsMode::Classic);
    CHECK(c.haptics_gain == doctest::Approx(2.5f));
    CHECK(c.haptics_lowpass_hz == 160.0f);
    CHECK(c.haptics_rumble_mix == doctest::Approx(0.5f));
    CHECK(c.haptics_source == HapticsSource::Endpoint);
    CHECK(c.haptics_rumble_low_hz == 60.0f);
    CHECK(c.haptics_rumble_high_hz == 200.0f);
    CHECK(parse_config("[haptics]\nmode = OFF\n").haptics_mode == HapticsMode::Off);
    CHECK(parse_config("[haptics]\nsource = none\n").haptics_source == HapticsSource::None);
}

TEST_CASE("config: haptics values out of range keep their defaults") {
    CHECK(parse_config("[haptics]\nmode = loud\n").haptics_mode == HapticsMode::Audio);
    CHECK(parse_config("[haptics]\ngain = 4.5\n").haptics_gain == 1.0f);
    CHECK(parse_config("[haptics]\ngain = 4\n").haptics_gain == 4.0f);
    CHECK(parse_config("[haptics]\nlowpass_hz = 39\n").haptics_lowpass_hz == 200.0f);
    CHECK(parse_config("[haptics]\nlowpass_hz = 1001\n").haptics_lowpass_hz == 200.0f);
    CHECK(parse_config("[haptics]\nlowpass_hz = 40\n").haptics_lowpass_hz == 40.0f);
    CHECK(parse_config("[haptics]\nrumble_mix = 2.1\n").haptics_rumble_mix == 1.0f);
    CHECK(parse_config("[haptics]\nsource = speakers\n").haptics_source == HapticsSource::Process);
    CHECK(parse_config("[haptics]\nrumble_low_hz = 19\n").haptics_rumble_low_hz == 70.0f);
    CHECK(parse_config("[haptics]\nrumble_high_hz = 501\n").haptics_rumble_high_hz == 180.0f);
}
