#include "doctest.h"

#include "ow2ds/config.h"
#include "ow2ds/settings.h"

#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace ow2ds;

namespace {

std::string text_of(const char* id, const Config& c) {
    const SettingDef* d = find_setting(id);
    REQUIRE(d != nullptr);
    return setting_text(*d, c);
}

}  // namespace

TEST_CASE("settings: every key is unique and findable") {
    std::set<std::string> seen;
    for (const SettingDef& d : all_settings()) {
        const std::string id = std::string(d.section) + "." + std::string(d.key);
        CHECK_MESSAGE(seen.insert(id).second, id);
        CHECK(find_setting(id) == &d);
        CHECK(find_setting(d.section, d.key) == &d);
        CHECK_FALSE(d.description.empty());
    }
    CHECK(find_setting("rumble.nope") == nullptr);
    CHECK(find_setting("rumble") == nullptr);
    CHECK(find_setting("") == nullptr);
}

TEST_CASE("settings: each default text parses to the Config default") {
    const Config defaults;
    for (const SettingDef& d : all_settings()) {
        std::string why;
        const auto v = parse_setting(d, d.default_text, &why);
        CHECK_MESSAGE(v.has_value(), d.key);
        if (!v) continue;
        CHECK_MESSAGE(format_setting(d, *v) == setting_text(d, defaults), d.key);
    }
}

TEST_CASE("settings: the existing keys keep their names") {
    for (const char* id :
         {"general.enabled", "general.log", "input.slot", "input.touchpad_as_back",
          "rumble.enabled", "rumble.scale", "rumble.timeout_seconds", "lightbar.color",
          "lightbar.player_leds", "triggers.enabled", "triggers.strength_scale",
          "triggers.fire_at_break", "triggers.actuation", "triggers.status_zones",
          "triggers.zone_width", "triggers.zone_offset", "triggers.feedback_offset",
          "triggers.pressed_value", "triggers.min_pressed", "triggers.max_press_point",
          "haptics.mode", "haptics.source", "haptics.gain", "haptics.lowpass_hz",
          "haptics.rumble_mix", "haptics.rumble_low_hz", "haptics.rumble_high_hz", "haptics.gate",
          "haptics.highpass_hz", "haptics.lowpass_order", "haptics.ceiling",
          "haptics.fast_attack_ms", "haptics.fast_release_ms", "haptics.slow_attack_ms",
          "haptics.slow_release_ms", "haptics.onset_range", "haptics.sustain",
          "haptics.gate_open_dbfs", "haptics.gate_relative_db", "haptics.gate_hysteresis_db",
          "haptics.gate_hold_ms", "haptics.peak_window_s", "haptics.gate_attack_ms",
          "haptics.gate_release_ms", "haptics.beat_lock", "haptics.beat_min_interval_s",
          "haptics.beat_max_interval_s", "haptics.beat_tolerance", "haptics.beat_count",
          "haptics.beat_suppression", "haptics.fatigue_threshold", "haptics.fatigue_db",
          "haptics.fatigue_window_s", "haptics.fatigue_attack_s", "haptics.fatigue_release_s",
          "haptics.duck_db", "haptics.duck_attack_ms", "haptics.duck_release_ms",
          "haptics.pause_fade_ms", "haptics.wwise_probe", "haptics.wwise_probe_buses",
          "haptics.drive", "haptics.drive_buses", "haptics.drive_share_floor",
          "haptics.drive_share_full", "haptics.drive_attack_ms", "haptics.drive_release_ms"}) {
        CHECK_MESSAGE(find_setting(id) != nullptr, id);
    }
}

TEST_CASE("settings: the design guide's options exist with safe defaults") {
    const Config c;
    CHECK(c.effects);
    CHECK(c.lightbar_enabled);
    CHECK(c.lightbar_brightness == 1.0f);
    CHECK(c.lightbar_flashing);
    CHECK_FALSE(c.lightbar_resting_custom);
    CHECK(c.trigger_resistance_scale == 1.0f);
    CHECK(c.trigger_vibration_scale == 1.0f);
    CHECK(c.game_rumble);
    CHECK(c.game_triggers);
    CHECK(c.game_lightbar);
    CHECK(text_of("general.effects", c) == "yes");
    CHECK(text_of("lightbar.brightness", c) == "1");
    CHECK(text_of("lightbar.resting", c) == "game");
}

TEST_CASE("settings: parse rejects with a reason") {
    std::string why;
    CHECK_FALSE(parse_setting(*find_setting("rumble.scale"), "2.5", &why));
    CHECK(why.find("0 to 2") != std::string::npos);
    CHECK_FALSE(parse_setting(*find_setting("general.enabled"), "maybe", &why));
    CHECK(why.find("yes or no") != std::string::npos);
    CHECK_FALSE(parse_setting(*find_setting("haptics.mode"), "loud", &why));
    CHECK(why.find("audio") != std::string::npos);
    CHECK_FALSE(parse_setting(*find_setting("lightbar.color"), "1,2", &why));
    CHECK(why.find("red,green,blue") != std::string::npos);
    CHECK_FALSE(parse_setting(*find_setting("haptics.beat_count"), "1", &why));
    CHECK(why.find("2 to 8") != std::string::npos);
    CHECK_FALSE(parse_setting(*find_setting("haptics.wwise_probe_buses"), " , ", &why));
}

TEST_CASE("settings: assign changes only valid values") {
    Config c;
    std::string why;
    CHECK(assign_setting(c, "rumble.scale", " 1.5 ", &why));
    CHECK(c.rumble_scale == doctest::Approx(1.5f));
    CHECK_FALSE(assign_setting(c, "rumble.scale", "3", &why));
    CHECK(c.rumble_scale == doctest::Approx(1.5f));
    CHECK_FALSE(assign_setting(c, "rumble.bogus", "1", &why));
    CHECK(why.find("unknown setting") != std::string::npos);
    CHECK(assign_setting(c, "input.slot", "AUTO", &why));
    CHECK(c.slot == -1);
    CHECK(assign_setting(c, "input.slot", "2", &why));
    CHECK(text_of("input.slot", c) == "2");
    CHECK(assign_setting(c, "triggers.pressed_value", "Full", &why));
    CHECK(c.actuation.pressed_full);
    CHECK(text_of("triggers.pressed_value", c) == "full");
    CHECK(assign_setting(c, "haptics.lowpass_order", "2", &why));
    CHECK(c.haptics.lowpass_order == 2);
    CHECK(assign_setting(c, "lightbar.color", "1, 2,3", &why));
    CHECK(text_of("lightbar.color", c) == "1,2,3");
    CHECK(assign_setting(c, "haptics.gate_open_dbfs", "-40.5", &why));
    CHECK(text_of("haptics.gate_open_dbfs", c) == "-40.5");
    // Kept from the original parser: 0 is read as 1, so a press always reaches the game.
    CHECK(assign_setting(c, "triggers.min_pressed", "0", &why));
    CHECK(c.actuation.min_pressed == 1);
}

TEST_CASE("settings: float text is locale-free and short") {
    Config c;
    std::string why;
    REQUIRE(assign_setting(c, "haptics.ceiling", "0.05", &why));
    CHECK(text_of("haptics.ceiling", c) == "0.05");
    REQUIRE(assign_setting(c, "haptics.beat_tolerance", "0.15", &why));
    CHECK(text_of("haptics.beat_tolerance", c) == "0.15");
    CHECK(text_of("triggers.zone_offset", c) == "-25");
    CHECK(text_of("haptics.lowpass_hz", c) == "150");
}

TEST_CASE("settings: runtime-only settings are neither read from nor saved to the ini") {
    const SettingDef* g = find_setting("game.rumble");
    REQUIRE(g != nullptr);
    CHECK_FALSE(g->persisted);
    CHECK(parse_config("[game]\nrumble = no\n").game_rumble);
    CHECK(default_config_text().find("[game]") == std::string::npos);
}

TEST_CASE("settings: step moves within range") {
    const SettingDef& scale = *find_setting("rumble.scale");
    auto v = step_setting(scale, SettingValue{1.0f}, +1);
    REQUIRE(v);
    CHECK(std::get<float>(*v) == doctest::Approx(1.1f));
    v = step_setting(scale, SettingValue{2.0f}, +1);
    CHECK(std::get<float>(*v) == doctest::Approx(2.0f));
    v = step_setting(scale, SettingValue{0.0f}, -1);
    CHECK(std::get<float>(*v) == doctest::Approx(0.0f));
    const SettingDef& mode = *find_setting("haptics.mode");
    v = step_setting(mode, SettingValue{2}, +1);
    CHECK(std::get<int>(*v) == 0);
    v = step_setting(mode, SettingValue{0}, -1);
    CHECK(std::get<int>(*v) == 2);
    const SettingDef& on = *find_setting("general.effects");
    v = step_setting(on, SettingValue{true}, +1);
    CHECK_FALSE(std::get<bool>(*v));
    CHECK_FALSE(step_setting(*find_setting("lightbar.color"), SettingValue{Rgb{}}, +1));
}

TEST_CASE("settings: validate_config_text reports bad and unknown lines") {
    const auto problems = validate_config_text(
        "[rumble]\nscale = 9\nenabled = no\nbogus = 1\n[nowhere]\nx = 1\n[game]\nrumble = no\n");
    REQUIRE(problems.size() == 4);
    CHECK(problems[0].line == 2);
    CHECK(problems[0].message.find("rumble.scale") != std::string::npos);
    CHECK(problems[1].message.find("unknown") != std::string::npos);
    CHECK(problems[2].message.find("nowhere") != std::string::npos);
    CHECK(problems[3].message.find("not read from the file") != std::string::npos);
    CHECK(validate_config_text(default_config_text()).empty());
}

TEST_CASE("settings: diff names what changed") {
    Config a, b;
    b.rumble_scale = 0.5f;
    b.lightbar_color = Rgb{1, 2, 3};
    const auto changed = changed_settings(a, b);
    REQUIRE(changed.size() == 2);
    CHECK(changed[0]->key == "scale");
    CHECK(changed[1]->key == "color");
}

TEST_CASE("settings: update_ini_text keeps comments and unknown lines") {
    Config c;
    c.rumble_scale = 0.5f;
    c.lightbar_color = Rgb{9, 8, 7};
    const std::string before =
        "; my notes\r\n[rumble]\r\n  Scale = 1.0   ; I like it\r\nwhatever = keep me\r\n\r\n"
        "[lightbar]\r\n# colour\r\n";
    const std::string after = update_ini_text(before, c);
    CHECK(after.find("; my notes\r\n") == 0);
    CHECK(after.find("  Scale = 0.5   ; I like it\r\n") != std::string::npos);
    CHECK(after.find("whatever = keep me\r\n") != std::string::npos);
    CHECK(after.find("color = 9,8,7\r\n") != std::string::npos);
    CHECK(after.find("\n[haptics]\r\n") != std::string::npos);
    CHECK(after.find("[game]") == std::string::npos);
    const Config back = parse_config(after);
    CHECK(back == c);
    // Saving again changes nothing.
    CHECK(update_ini_text(after, c) == after);
}

TEST_CASE("settings: a comment just above a header stays with that header") {
    Config c;
    const std::string before = "[general]\nlog = yes\n\n; my input notes\n[input]\nslot = auto\n";
    const std::string after = update_ini_text(before, c);
    // New [general] keys go after the last key, not between the comment and
    // the header it describes.
    CHECK(after.find("; my input notes\n[input]\n") != std::string::npos);
    CHECK(after.find("effects = yes") < after.find("; my input notes"));
    CHECK(parse_config(after) == c);
}

TEST_CASE("settings: update_ini_text on an empty file writes every saved setting") {
    Config c;
    c.trigger_strength_scale = 0.75f;
    const std::string text = update_ini_text("", c);
    CHECK(parse_config(text) == c);
    CHECK(validate_config_text(text).empty());
}

TEST_CASE("settings: install.md lists every saved setting with its default") {
#ifdef OW2DS_SOURCE_DIR
    const std::string path = std::string(OW2DS_SOURCE_DIR) + "/docs/install.md";
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    std::stringstream ss;
    ss << in.rdbuf();
    std::string doc = ss.str();
    const std::string begin = "<!-- settings table: generated from core/src/settings.cpp -->\n";
    const std::string end = "<!-- end of settings table -->\n";
    const std::size_t b = doc.find(begin);
    const std::size_t e = doc.find(end);
    const std::string table = settings_markdown();
    if (std::getenv("OW2DS_UPDATE_DOCS") != nullptr && b != std::string::npos &&
        e != std::string::npos && e > b) {
        doc.replace(b + begin.size(), e - b - begin.size(), table);
        std::ofstream(path, std::ios::binary) << doc;
        return;
    }
    REQUIRE(b != std::string::npos);
    REQUIRE(e != std::string::npos);
    CHECK_MESSAGE(doc.substr(b + begin.size(), e - b - begin.size()) == table,
                  "docs/install.md's settings table is stale: run "
                  "OW2DS_UPDATE_DOCS=1 build/host/ow2ds_tests -tc=\"settings: install.md*\"");
#endif
}
