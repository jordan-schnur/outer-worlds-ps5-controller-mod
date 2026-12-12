#include "doctest.h"

#include "ow2ds/setting_rows.h"
#include "ow2ds/settings.h"
#include "ow2ds/settings_protocol.h"

#include <string>

using namespace ow2ds;

namespace {
SettingsOutcome ask(Config& c, PackSettings& p, const char* line) {
    return handle_settings_request(c, p, *parse_settings_request(line));
}
}  // namespace

TEST_CASE("setting rows: a compiled setting as a row") {
    Config c;
    c.rumble_scale = 0.5f;
    const SettingRow r = row_from_def(*find_setting("rumble.scale"), c);
    CHECK(row_id(r) == "rumble.scale");
    CHECK(r.type == SettingType::Float);
    CHECK(r.value == "0.5");
    CHECK(r.default_text == "1.0");
    CHECK_FALSE(r.pack);
    CHECK(row_range_text(r) == setting_range_text(*find_setting("rumble.scale")));
    CHECK(step_row(r, +1).value() != "0.5");
    std::string why;
    CHECK(normalize_row_value(r, "2", &why) == "2");
    CHECK_FALSE(normalize_row_value(r, "3", &why));
    CHECK_FALSE(why.empty());
}

TEST_CASE("setting rows: the describe line round-trips, spaces and all") {
    Config c;
    for (const SettingDef& d : all_settings()) {
        const SettingRow r = row_from_def(d, c);
        const auto back = parse_row_line(format_row_line(r));
        REQUIRE(back);
        CHECK(row_id(*back) == row_id(r));
        CHECK(back->type == r.type);
        CHECK(back->apply == r.apply);
        CHECK(back->persisted == r.persisted);
        CHECK(back->min == doctest::Approx(r.min));
        CHECK(back->max == doctest::Approx(r.max));
        CHECK(back->choices == r.choices);
        CHECK(back->default_text == r.default_text);  // the bus list has spaces
        CHECK(back->description == r.description);
    }
    CHECK_FALSE(parse_row_line("row nonsense"));
    CHECK_FALSE(parse_row_line("row a.b float live core 2..1 1 backwards"));
    CHECK_FALSE(parse_row_line("value a.b 1"));
}

TEST_CASE("setting rows: define parses a game pack's row") {
    std::string why;
    auto r = parse_define("mygame.aim_assist_rumble float 0..2 1.0 Rumble when aim assist locks on.", &why);
    REQUIRE(r);
    CHECK(row_id(*r) == "mygame.aim_assist_rumble");
    CHECK(r->type == SettingType::Float);
    CHECK(r->min == 0);
    CHECK(r->max == 2);
    CHECK(r->default_text == "1.0");
    CHECK(r->value == "1");  // values are in the ini spelling
    CHECK(r->description == "Rumble when aim assist locks on.");
    CHECK(r->pack);

    r = parse_define("mygame.style choice soft|hard soft How the triggers feel.", &why);
    REQUIRE(r);
    CHECK(r->choices == std::vector<std::string>{"soft", "hard"});
    REQUIRE(parse_define("mygame.flash bool - yes Flash on damage.", &why));
    REQUIRE(parse_define("mygame.tint color - 255,0,0 Damage colour.", &why));
    REQUIRE(parse_define("mygame.count int 0..10 3 Pulses.", &why));

    // Every mistake is refused with a reason.
    for (const char* bad : {
             "",                                              // nothing
             "nodot float 0..1 0 x",                          // no section
             "rumble.extra float 0..1 0 x",                   // a built-in section
             "game.extra bool - yes x",                       // the [game] mirror is built in
             "mygame.Bad-Key bool - yes x",                   // characters
             "mygame.x list - a,b x",                         // lists are not for packs
             "mygame.x float 2..1 1 x",                       // range backwards
             "mygame.x float 0..1 5 x",                       // default out of range
             "mygame.x choice - a x",                         // a choice without choices
             "mygame.x bool - yes",                           // no description
             "mygame.x int -5..5 0 x",                        // ints are 0 to 9999
             "mygame.x int 0..100000 5 x",
             "mygame.x choice a|b| a x",                      // an empty choice
             "mygame.x choice a|a a x",                       // a repeated choice
         }) {
        why.clear();
        CHECK_MESSAGE(!parse_define(bad, &why), bad);
        CHECK_MESSAGE(!why.empty(), bad);
    }
}

TEST_CASE("setting rows: the pipe's define, get, set, list and describe") {
    Config c;
    PackSettings pack;
    pack.set_ini_text("[mygame]\nstrength = 1.5\nflash = maybe\n");

    auto out = ask(c, pack, "define mygame.strength float 0..2 1.0 How hard.");
    REQUIRE(out.replies.size() == 1);
    CHECK(out.replies[0] == "ok define mygame.strength");
    CHECK(ask(c, pack, "get mygame.strength").replies[0] == "value mygame.strength 1.5");  // from the ini

    // An invalid stored value falls back to the default.
    ask(c, pack, "define mygame.flash bool - yes Flash.");
    CHECK(ask(c, pack, "get mygame.flash").replies[0] == "value mygame.flash yes");

    out = ask(c, pack, "set mygame.strength 0.25");
    CHECK(out.replies[0] == "ok mygame.strength 0.25 live");
    CHECK(out.pack_changed);
    CHECK_FALSE(out.changed);
    out = ask(c, pack, "set mygame.strength 9");
    CHECK(out.replies[0].rfind("error mygame.strength ", 0) == 0);
    CHECK_FALSE(out.pack_changed);

    out = ask(c, pack, "define rumble.scale float 0..1 1 Not yours.");
    CHECK(out.replies[0].rfind("error define ", 0) == 0);

    // Redefining with the same type keeps the value; a new type resets it.
    ask(c, pack, "define mygame.strength float 0..2 1.0 How hard, reworded.");
    CHECK(ask(c, pack, "get mygame.strength").replies[0] == "value mygame.strength 0.25");
    ask(c, pack, "define mygame.strength int 0..5 2 Now whole.");
    CHECK(ask(c, pack, "get mygame.strength").replies[0] == "value mygame.strength 2");

    out = ask(c, pack, "list");
    CHECK(out.replies.back() == "end");
    CHECK(out.replies[out.replies.size() - 2] == "value mygame.flash yes");

    out = ask(c, pack, "describe");
    CHECK(out.replies.back() == "end");
    CHECK(out.replies.size() == all_settings().size() + 2 + 1);
    const auto last = parse_row_line(out.replies[out.replies.size() - 2]);
    REQUIRE(last);
    CHECK(row_id(*last) == "mygame.flash");
    CHECK(last->pack);
}

TEST_CASE("setting rows: pack values are saved in their own section") {
    PackSettings pack;
    pack.set_ini_text("");
    std::string why;
    pack.define(*parse_define("mygame.strength float 0..2 1.0 How hard.", &why), &why);
    REQUIRE(pack.set("mygame.strength", "0.5", &why));
    Config c;
    const std::string text = update_ini_text("[general]\nlog = yes\n", c, pack.ini_values());
    CHECK(text.find("[mygame]\n; How hard. (0 to 2)\nstrength = 0.5\n") != std::string::npos);
    // Saved again, the line is updated in place.
    REQUIRE(pack.set("mygame.strength", "2", &why));
    const std::string again = update_ini_text(text, c, pack.ini_values());
    CHECK(again.find("strength = 2\n") != std::string::npos);
    CHECK(again.find("strength = 0.5") == std::string::npos);
    CHECK(ini_value(again, "mygame", "strength") == "2");
    CHECK_FALSE(ini_value(again, "mygame", "missing"));
}

TEST_CASE("setting rows: a pack cannot grow without end") {
    PackSettings pack;
    std::string why;
    for (std::size_t i = 0; i < PackSettings::kMaxRows; ++i)
        REQUIRE(pack.define(*parse_define(("p.k" + std::to_string(i) + " bool - yes x").c_str(), &why), &why));
    CHECK_FALSE(pack.define(*parse_define("p.one_more bool - yes x", &why), &why));
    CHECK_FALSE(why.empty());
    // Redefining an existing row is still allowed at the cap.
    CHECK(pack.define(*parse_define("p.k0 bool - no x", &why), &why));
}
