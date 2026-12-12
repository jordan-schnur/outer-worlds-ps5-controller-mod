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
    CHECK(c.haptics_gain == 0.5f);
    CHECK(c.haptics_lowpass_hz == 150.0f);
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
    CHECK(parse_config("[haptics]\ngain = 4.5\n").haptics_gain == 0.5f);
    CHECK(parse_config("[haptics]\ngain = 4\n").haptics_gain == 4.0f);
    CHECK(parse_config("[haptics]\nlowpass_hz = 39\n").haptics_lowpass_hz == 150.0f);
    CHECK(parse_config("[haptics]\nlowpass_hz = 1001\n").haptics_lowpass_hz == 150.0f);
    CHECK(parse_config("[haptics]\nlowpass_hz = 40\n").haptics_lowpass_hz == 40.0f);
    CHECK(parse_config("[haptics]\nrumble_mix = 2.1\n").haptics_rumble_mix == 1.0f);
    CHECK(parse_config("[haptics]\nsource = speakers\n").haptics_source == HapticsSource::Process);
    CHECK(parse_config("[haptics]\nrumble_low_hz = 19\n").haptics_rumble_low_hz == 70.0f);
    CHECK(parse_config("[haptics]\nrumble_high_hz = 501\n").haptics_rumble_high_hz == 180.0f);
}

TEST_CASE("config: every haptics tuning key is read") {
    const Config c = parse_config(
        "[haptics]\n"
        "gate = off\nhighpass_hz = 0\nlowpass_order = 2\nceiling = 0.8\n"
        "fast_attack_ms = 2\nfast_release_ms = 90\nslow_attack_ms = 200\nslow_release_ms = 1500\n"
        "onset_range = 2\nsustain = 0.3\n"
        "gate_open_dbfs = -40\ngate_relative_db = -18.5\ngate_hysteresis_db = 3\ngate_hold_ms = 70\n"
        "peak_window_s = 5\ngate_attack_ms = 2\ngate_release_ms = 100\n"
        "beat_lock = no\nbeat_min_interval_s = 0.3\nbeat_max_interval_s = 1.2\n"
        "beat_tolerance = 0.1\nbeat_count = 4\nbeat_suppression = 0.5\n"
        "fatigue_threshold = 0.4\nfatigue_db = 6\nfatigue_window_s = 8\n"
        "fatigue_attack_s = 2\nfatigue_release_s = 4\n"
        "duck_db = 6\nduck_attack_ms = 10\nduck_release_ms = 200\npause_fade_ms = 30\n");
    const HapticsTuning& t = c.haptics;
    CHECK_FALSE(t.gate);
    CHECK(t.highpass_hz == 0.0f);
    CHECK(t.lowpass_order == 2);
    CHECK(t.ceiling == doctest::Approx(0.8f));
    CHECK(t.fast_attack_ms == 2.0f);
    CHECK(t.fast_release_ms == 90.0f);
    CHECK(t.slow_attack_ms == 200.0f);
    CHECK(t.slow_release_ms == 1500.0f);
    CHECK(t.onset_range == 2.0f);
    CHECK(t.sustain == doctest::Approx(0.3f));
    CHECK(t.gate_open_dbfs == -40.0f);
    CHECK(t.gate_relative_db == doctest::Approx(-18.5f));
    CHECK(t.gate_hysteresis_db == 3.0f);
    CHECK(t.gate_hold_ms == 70.0f);
    CHECK(t.peak_window_s == 5.0f);
    CHECK(t.gate_attack_ms == 2.0f);
    CHECK(t.gate_release_ms == 100.0f);
    CHECK_FALSE(t.beat_lock);
    CHECK(t.beat_min_interval_s == doctest::Approx(0.3f));
    CHECK(t.beat_max_interval_s == doctest::Approx(1.2f));
    CHECK(t.beat_tolerance == doctest::Approx(0.1f));
    CHECK(t.beat_count == 4);
    CHECK(t.beat_suppression == doctest::Approx(0.5f));
    CHECK(t.fatigue_threshold == doctest::Approx(0.4f));
    CHECK(t.fatigue_db == 6.0f);
    CHECK(t.fatigue_window_s == 8.0f);
    CHECK(t.fatigue_attack_s == 2.0f);
    CHECK(t.fatigue_release_s == 4.0f);
    CHECK(t.duck_db == 6.0f);
    CHECK(t.duck_attack_ms == 10.0f);
    CHECK(t.duck_release_ms == 200.0f);
    CHECK(t.pause_fade_ms == 30.0f);
}

TEST_CASE("config: haptics tuning values out of range keep their defaults") {
    const HapticsTuning d;
    const auto t = [](const char* line) { return parse_config(std::string("[haptics]\n") + line).haptics; };
    CHECK(t("gate_open_dbfs = 3\n").gate_open_dbfs == d.gate_open_dbfs);
    CHECK(t("gate_open_dbfs = -81\n").gate_open_dbfs == d.gate_open_dbfs);
    CHECK(t("gate_open_dbfs = --3\n").gate_open_dbfs == d.gate_open_dbfs);
    CHECK(t("gate_open_dbfs = -\n").gate_open_dbfs == d.gate_open_dbfs);
    CHECK(t("lowpass_order = 3\n").lowpass_order == d.lowpass_order);
    CHECK(t("ceiling = 0\n").ceiling == d.ceiling);
    CHECK(t("sustain = 1.5\n").sustain == d.sustain);
    CHECK(t("beat_count = 1\n").beat_count == d.beat_count);
    CHECK(t("beat_count = 9\n").beat_count == d.beat_count);
    CHECK(t("highpass_hz = -5\n").highpass_hz == d.highpass_hz);
    CHECK(t("duck_db = 41\n").duck_db == d.duck_db);
}

TEST_CASE("config: the default text lists every haptics tuning key at its default") {
    const std::string text = default_config_text();
    for (const char* key : {"gate", "highpass_hz", "lowpass_order", "ceiling", "fast_attack_ms",
                            "fast_release_ms", "slow_attack_ms", "slow_release_ms", "onset_range",
                            "sustain", "gate_open_dbfs", "gate_relative_db", "gate_hysteresis_db",
                            "gate_hold_ms", "peak_window_s", "gate_attack_ms", "gate_release_ms",
                            "beat_lock", "beat_min_interval_s", "beat_max_interval_s",
                            "beat_tolerance", "beat_count", "beat_suppression",
                            "fatigue_threshold", "fatigue_db", "fatigue_window_s",
                            "fatigue_attack_s", "fatigue_release_s", "duck_db", "duck_attack_ms",
                            "duck_release_ms", "pause_fade_ms"}) {
        CHECK_MESSAGE(text.find(std::string("\n") + key + " = ") != std::string::npos, key);
    }
    CHECK(parse_config(text) == Config{});
}

TEST_CASE("config: actuation keys and defaults") {
    const Config d = parse_config("");
    CHECK(d.actuation == ActuationConfig{});
    CHECK(d.actuation.enabled);
    CHECK(d.actuation.min_pressed == 64);
    CHECK(d.actuation.max_press_point == 235);
    CHECK(d.actuation.mode == ActuationMode::Status);
    CHECK(d.actuation.zone_width == doctest::Approx(36.0f));
    CHECK(d.actuation.zone_offset == doctest::Approx(-25.0f));
    CHECK(d.actuation.feedback_offset == 18);
    CHECK(d.actuation.status_zones == 1);
    const Config c = parse_config(
        "[triggers]\nfire_at_break = no\nactuation = RAW\nstatus_zones = 2\nzone_width = 20\nzone_offset = -5.5\n"
        "feedback_offset = 9\nmin_pressed = 40\npressed_value = FULL\nmax_press_point = 200\n");
    CHECK_FALSE(c.actuation.enabled);
    CHECK(c.actuation.zone_width == doctest::Approx(20.0f));
    CHECK(c.actuation.zone_offset == doctest::Approx(-5.5f));
    CHECK(c.actuation.feedback_offset == 9);
    CHECK(c.actuation.min_pressed == 40);
    CHECK(c.actuation.pressed_full);
    CHECK(c.actuation.max_press_point == 200);
    CHECK(c.actuation.mode == ActuationMode::Raw);
    CHECK(c.actuation.status_zones == 2);
    CHECK(parse_config("[triggers]\nactuation = off\n").actuation.mode == ActuationMode::Off);
    CHECK(parse_config("[triggers]\nactuation = status\n").actuation.mode == ActuationMode::Status);
}

TEST_CASE("config: bad actuation values keep the defaults") {
    const Config c = parse_config(
        "[triggers]\nzone_width = 0\nzone_offset = 9999\nmin_pressed = 300\n"
        "pressed_value = maybe\nmax_press_point = -4\nfeedback_offset = x\nactuation = sideways\nstatus_zones = 9\n");
    CHECK(c.actuation == ActuationConfig{});
}

TEST_CASE("config: default_config_text round-trips the actuation defaults") {
    CHECK(parse_config(default_config_text()).actuation == ActuationConfig{});
    CHECK(default_config_text().find("fire_at_break = yes") != std::string::npos);
}
