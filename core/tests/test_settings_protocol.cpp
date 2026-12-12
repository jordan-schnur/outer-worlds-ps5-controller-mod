#include "doctest.h"

#include "ow2ds/settings.h"
#include "ow2ds/settings_protocol.h"

#include <string>

using namespace ow2ds;

TEST_CASE("settings protocol: parse") {
    auto r = parse_settings_request("set rumble.scale 0.5");
    REQUIRE(r);
    CHECK(r->verb == SettingsVerb::Set);
    CHECK(r->key == "rumble.scale");
    CHECK(r->value == "0.5");
    CHECK(r->error.empty());

    r = parse_settings_request("set haptics.wwise_probe_buses SFX, Music\r");
    REQUIRE(r);
    CHECK(r->value == "SFX, Music");

    r = parse_settings_request("get lightbar.color");
    REQUIRE(r);
    CHECK(r->verb == SettingsVerb::Get);
    CHECK(r->key == "lightbar.color");

    CHECK(parse_settings_request("list")->verb == SettingsVerb::List);
    CHECK(parse_settings_request("save")->verb == SettingsVerb::Save);
    CHECK(parse_settings_request("reload")->verb == SettingsVerb::Reload);

    // Not settings lines: device commands go to parse_command.
    CHECK_FALSE(parse_settings_request("trigger right off"));
    CHECK_FALSE(parse_settings_request("hello 2"));
    CHECK_FALSE(parse_settings_request(""));
    CHECK_FALSE(parse_settings_request("settle"));

    // Settings verbs, malformed: an error to report, never a change.
    for (const char* bad : {"set", "set rumble.scale", "set  rumble.scale 1", "get", "get a b",
                            "list x", "save now"}) {
        r = parse_settings_request(bad);
        REQUIRE_MESSAGE(r, bad);
        CHECK_MESSAGE(!r->error.empty(), bad);
    }
}

TEST_CASE("settings protocol: get and set") {
    Config c;
    auto out = handle_settings_request(c, *parse_settings_request("get rumble.scale"));
    REQUIRE(out.replies.size() == 1);
    CHECK(out.replies[0] == "value rumble.scale 1");
    CHECK_FALSE(out.changed);

    out = handle_settings_request(c, *parse_settings_request("set rumble.scale 0.25"));
    CHECK(out.replies[0] == "ok rumble.scale 0.25 live");
    CHECK(out.changed);
    CHECK(c.rumble_scale == doctest::Approx(0.25f));

    out = handle_settings_request(c, *parse_settings_request("set haptics.mode classic"));
    CHECK(out.replies[0] == "ok haptics.mode classic restart");

    out = handle_settings_request(c, *parse_settings_request("set rumble.scale 7"));
    CHECK(out.replies[0].rfind("error rumble.scale expected a number from 0 to 2", 0) == 0);
    CHECK_FALSE(out.changed);
    CHECK(c.rumble_scale == doctest::Approx(0.25f));

    out = handle_settings_request(c, *parse_settings_request("set rumble.nope 1"));
    CHECK(out.replies[0] == "error rumble.nope unknown setting");
    out = handle_settings_request(c, *parse_settings_request("get nope"));
    CHECK(out.replies[0] == "error nope unknown setting");

    // Setting the value it already has is fine and changes nothing.
    out = handle_settings_request(c, *parse_settings_request("set rumble.scale 0.25"));
    CHECK(out.replies[0] == "ok rumble.scale 0.25 live");
    CHECK_FALSE(out.changed);

    out = handle_settings_request(c, *parse_settings_request("set game.rumble no"));
    CHECK(out.replies[0] == "ok game.rumble no live");
    CHECK_FALSE(c.game_rumble);
}

TEST_CASE("settings protocol: list ends with end") {
    Config c;
    const auto out = handle_settings_request(c, *parse_settings_request("list"));
    REQUIRE(out.replies.size() == all_settings().size() + 1);
    CHECK(out.replies.front() == "value general.enabled yes");
    CHECK(out.replies.back() == "end");
}

TEST_CASE("settings protocol: save, reload and malformed lines leave the caller to act") {
    Config c;
    auto out = handle_settings_request(c, *parse_settings_request("save"));
    CHECK(out.save);
    CHECK(out.replies.empty());
    out = handle_settings_request(c, *parse_settings_request("reload"));
    CHECK(out.reload);
    out = handle_settings_request(c, *parse_settings_request("set rumble.scale"));
    REQUIRE(out.replies.size() == 1);
    CHECK(out.replies[0].rfind("error set ", 0) == 0);
}

TEST_CASE("settings protocol: reloading keeps the runtime-only values") {
    Config current;
    current.game_triggers = false;
    current.rumble_scale = 0.3f;
    const Config fresh = reloaded_config(current, "[rumble]\nscale = 1.5\n");
    CHECK(fresh.rumble_scale == doctest::Approx(1.5f));
    CHECK_FALSE(fresh.game_triggers);
}
