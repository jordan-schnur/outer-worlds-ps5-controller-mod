#include "doctest.h"

#include "ow2ds/actuation.h"

#include <algorithm>
#include <cstdint>
#include <string>

using namespace ow2ds;

namespace {

// Weapon 4..6 with the defaults: start zone 4 = 102, end zone 6 = 153.
const TriggerArgs kGun = TriggerWeapon{4, 6, 4};
const TriggerArgs kMelee = TriggerFeedback{4, 2};

// The first tests pin the raw mapping, with the even split they were written
// for; the defaults are the measured fit (see the status tests below).
ActuationConfig even_raw() {
    ActuationConfig c;
    c.mode = ActuationMode::Raw;
    c.zone_width = 25.5f;
    c.zone_offset = 0.0f;
    c.feedback_offset = 13;
    return c;
}

Actuation make(const TriggerArgs& e, const ActuationConfig& c = even_raw()) {
    Actuation a;
    a.set_effect(e, c);
    return a;
}

}  // namespace

TEST_CASE("actuation: no effect and Off pass the raw value through") {
    Actuation fresh;
    for (int v : {0, 1, 30, 200, 255}) CHECK(fresh.report(static_cast<std::uint8_t>(v)) == v);
    Actuation off = make(TriggerOff{});
    for (int v : {0, 77, 255}) CHECK(off.report(static_cast<std::uint8_t>(v)) == v);
    CHECK_FALSE(off.points().active);
}

TEST_CASE("actuation: disabled config passes everything through") {
    ActuationConfig c = even_raw();
    c.enabled = false;
    Actuation a = make(kGun, c);
    CHECK(a.report(120) == 120);
}

TEST_CASE("actuation: weapon presses at the end zone and releases at the start zone") {
    Actuation a = make(kGun);
    CHECK(a.points() == ActuationPoints{true, 153, 102});
    CHECK(a.report(0) == 0);
    CHECK(a.report(152) == 0);  // inside the click, not yet through it
    CHECK(a.report(153) >= 64);
    CHECK(a.report(130) >= 64);  // hysteresis: still pressed between the points
    CHECK(a.report(102) >= 64);
    CHECK(a.report(101) == 0);
    CHECK(a.report(140) == 0);  // back above start but below press: stays released
}

TEST_CASE("actuation: no chatter around either point") {
    Actuation a = make(kGun);
    int changes = 0;
    int prev = 0;
    // Jitter of +-3 around the press point, then around the release point.
    for (int v : {150, 156, 150, 156, 153, 151, 155}) {
        const int r = a.report(static_cast<std::uint8_t>(v));
        if ((r != 0) != (prev != 0)) ++changes;
        prev = r;
    }
    CHECK(changes == 1);  // pressed once, never released by the jitter
    for (int v : {104, 99, 104, 99, 103, 100}) {
        const int r = a.report(static_cast<std::uint8_t>(v));
        if ((r != 0) != (prev != 0)) ++changes;
        prev = r;
    }
    CHECK(changes == 2);  // released once
}

TEST_CASE("actuation: scaled value spans min_pressed to 255 and always exceeds min_pressed") {
    Actuation a = make(kGun);
    CHECK(a.report(153) == 64);
    CHECK(a.report(255) == 255);
    int last = 64;
    for (int v = 153; v <= 255; ++v) {
        const int r = a.report(static_cast<std::uint8_t>(v));
        CHECK(r >= last);  // monotonic
        last = r;
    }
}

TEST_CASE("actuation: pressed_value full reports 255") {
    ActuationConfig c = even_raw();
    c.pressed_full = true;
    Actuation a = make(kGun, c);
    CHECK(a.report(152) == 0);
    CHECK(a.report(153) == 255);
    CHECK(a.report(200) == 255);
}

TEST_CASE("actuation: feedback presses a little past its zone and releases at the zone") {
    Actuation a = make(kMelee);
    CHECK(a.points() == ActuationPoints{true, 115, 102});
    CHECK(a.report(114) == 0);
    CHECK(a.report(115) >= 64);
    CHECK(a.report(102) >= 64);
    CHECK(a.report(101) == 0);
}

TEST_CASE("actuation: feedback at position 0 can still release") {
    Actuation a = make(TriggerFeedback{0, 3});
    CHECK(a.report(200) >= 64);
    CHECK(a.report(0) == 0);
    CHECK(a.report(1) == 0);  // no resistance below the press point
}

TEST_CASE("actuation: zero strength means no break, so passthrough") {
    CHECK_FALSE(make(TriggerFeedback{4, 0}).points().active);
    CHECK_FALSE(make(TriggerWeapon{4, 6, 0}).points().active);
}

TEST_CASE("actuation: slope presses at its start position") {
    Actuation a = make(TriggerSlope{3, 8, 2, 6});
    CHECK(a.points() == ActuationPoints{true, 90, 77});  // 76.5+13, 76.5 rounded
    CHECK(a.report(89) == 0);
    CHECK(a.report(90) >= 64);
}

TEST_CASE("actuation: multi-position feedback uses the first non-zero zone") {
    TriggerMultiFeedback m;
    m.strengths = {0, 0, 0, 5, 5, 5, 0, 0, 0, 0};
    Actuation a = make(m);
    CHECK(a.points() == ActuationPoints{true, 90, 77});
    TriggerMultiFeedback none;
    CHECK_FALSE(make(none).points().active);
}

TEST_CASE("actuation: vibration effects pass through") {
    CHECK_FALSE(make(TriggerVibration{2, 5, 30}).points().active);
    CHECK_FALSE(make(TriggerMultiVibration{}).points().active);
    Actuation a = make(TriggerVibration{2, 5, 30});
    CHECK(a.report(40) == 40);
}

TEST_CASE("actuation: zone mapping honours width, offset and clamping") {
    ActuationConfig c = even_raw();
    c.zone_width = 20.0f;
    c.zone_offset = 10.0f;
    CHECK(actuation_points(kGun, c).press == 130);   // 10 + 6*20
    CHECK(actuation_points(kGun, c).release == 90);  // 10 + 4*20
    c.zone_offset = -50.0f;
    c.zone_width = 60.0f;
    // End zone 8 would be 430: clamped to the safe maximum.
    CHECK(actuation_points(TriggerWeapon{2, 8, 3}, c).press == 235);
    CHECK(actuation_points(TriggerWeapon{2, 8, 3}, c).release >= 1);
}

TEST_CASE("actuation: every valid effect lets a full pull press") {
    for (int s = 2; s <= 7; ++s)
        for (int e = s + 1; e <= 8; ++e) {
            Actuation a = make(TriggerWeapon{static_cast<std::uint8_t>(s), static_cast<std::uint8_t>(e), 8});
            CHECK(a.report(255) == 255);
            CHECK(a.points().press <= 235);
            CHECK(a.points().release < a.points().press);
            CHECK(a.report(0) == 0);
        }
    for (int p = 0; p <= 9; ++p) {
        Actuation a = make(TriggerFeedback{static_cast<std::uint8_t>(p), 8});
        CHECK(a.report(255) == 255);
        CHECK(a.report(0) == 0);
    }
    for (int sp = 0; sp <= 8; ++sp) {
        Actuation a = make(TriggerSlope{static_cast<std::uint8_t>(sp), 9, 1, 8});
        CHECK(a.report(255) == 255);
        CHECK(a.report(0) == 0);
    }
    for (int z = 0; z < 10; ++z) {
        TriggerMultiFeedback m;
        m.strengths[static_cast<std::size_t>(z)] = 8;
        Actuation a = make(m);
        CHECK(a.report(255) == 255);
        CHECK(a.report(0) == 0);
    }
}

TEST_CASE("actuation: hostile config still cannot make the trigger unable to fire") {
    ActuationConfig c = even_raw();
    c.zone_width = 1000.0f;
    c.zone_offset = 1000.0f;
    c.max_press_point = 300;  // over 255
    Actuation a = make(kGun, c);
    CHECK(a.report(255) == 255);
    c.max_press_point = 0;
    Actuation b = make(kGun, c);
    CHECK(b.report(255) == 255);
    CHECK(b.report(0) == 0);
}

TEST_CASE("actuation: effect to Off while pressed keeps the game pressed, with no release") {
    Actuation a = make(kGun);
    CHECK(a.report(200) > 0);
    a.set_effect(TriggerOff{}, even_raw());
    CHECK(a.report(200) == 200);
    CHECK(a.report(120) == 120);
    CHECK(a.report(0) == 0);
}

TEST_CASE("actuation: effect to Off while held but unpressed does not press the game") {
    Actuation a = make(kGun);
    CHECK(a.report(120) == 0);  // in the click, game told released
    a.set_effect(TriggerOff{}, even_raw());
    // A reload begins with the finger down: raw must not appear as a press.
    CHECK(a.report(120) == 0);
    CHECK(a.report(60) == 0);
    CHECK(a.report(25) == 25);  // finger lifted below the game threshold: passthrough resumes
    CHECK(a.report(200) == 200);
}

TEST_CASE("actuation: suppression ends with the finger, never sticks") {
    Actuation a = make(kGun);
    a.report(120);
    a.set_effect(TriggerOff{}, even_raw());
    CHECK(a.report(120) == 0);
    CHECK(a.report(0) == 0);
    CHECK(a.report(255) == 255);
}

TEST_CASE("actuation: Off to weapon while the game sees a press stays pressed above the release point") {
    Actuation a;
    CHECK(a.report(130) == 130);  // passthrough, game is pressed
    a.set_effect(kGun, even_raw());
    CHECK(a.report(130) >= 64);  // between release (102) and press (153): no release
    CHECK(a.report(101) == 0);
}

TEST_CASE("actuation: Off to weapon below the release point releases") {
    Actuation a;
    CHECK(a.report(60) == 60);
    a.set_effect(kGun, even_raw());
    CHECK(a.report(60) == 0);
}

TEST_CASE("actuation: weapon to weapon mid-pull keeps a pressed trigger pressed") {
    Actuation a = make(kGun);
    CHECK(a.report(200) > 0);
    a.set_effect(TriggerWeapon{3, 5, 4}, even_raw());  // press 127, release 76
    CHECK(a.report(200) > 0);
    CHECK(a.report(80) > 0);
    CHECK(a.report(75) == 0);
}

TEST_CASE("actuation: weapon to weapon with a later press releases only below the new release point") {
    Actuation a = make(TriggerWeapon{2, 3, 4});  // press 76, release 51
    CHECK(a.report(100) > 0);
    a.set_effect(kGun, even_raw());  // press 153, release 102
    CHECK(a.report(100) == 0);  // below the new release point
}

TEST_CASE("actuation: identical effect again does not disturb the press") {
    Actuation a = make(kGun);
    CHECK(a.report(130) == 0);
    a.set_effect(kGun, even_raw());
    CHECK(a.report(130) == 0);
    CHECK(a.report(160) > 0);
    a.set_effect(kGun, even_raw());
    CHECK(a.report(130) > 0);
}

// ---- status method: the pad's own report of where the trigger is ----------

namespace {

// Status byte: high nibble status, low nibble zone.
constexpr std::uint8_t sb(int status, int zone) { return static_cast<std::uint8_t>(status << 4 | zone); }

ActuationConfig status_cfg() { return ActuationConfig{}; }  // the defaults

Actuation make_status(const TriggerArgs& e, const ActuationConfig& c = status_cfg()) {
    Actuation a;
    a.set_effect(e, c);
    return a;
}

}  // namespace

TEST_CASE("actuation: defaults use the status method and the measured zone fit") {
    const ActuationConfig c;
    CHECK(c.enabled);
    CHECK(c.mode == ActuationMode::Status);
    CHECK(c.zone_width == doctest::Approx(36.0f));
    CHECK(c.zone_offset == doctest::Approx(-25.0f));
    CHECK(c.status_zones == 1);
    // weapon 4..6: 36*6-25 = 191, 36*4-25 = 119
    CHECK(actuation_points(kGun, c) == ActuationPoints{true, 191, 119});
}

TEST_CASE("actuation: weapon follows the pad's status, not the raw value") {
    Actuation a = make_status(kGun);
    CHECK(a.method() == ActuationMethod::Status);
    CHECK(a.report(60, sb(0, 4)) == 0);
    CHECK(a.report(150, sb(1, 5)) == 0);   // inside the resistance
    CHECK(a.report(200, sb(1, 6)) == 0);   // raw past the raw-mapping press point, status says not snapped
    CHECK(a.report(205, sb(2, 7)) >= 64);  // snapped
    CHECK(a.report(150, sb(2, 5)) >= 64);  // status 2 holds until let back out
    CHECK(a.report(125, sb(1, 4)) >= 64);
    CHECK(a.report(100, sb(0, 4)) == 0);   // back before the start
}

TEST_CASE("actuation: a full pull fires whatever the status says") {
    Actuation a = make_status(kGun);
    CHECK(a.report(234, sb(1, 7)) == 0);
    CHECK(a.report(235, sb(1, 7)) >= 64);
    CHECK(a.report(255, sb(0, 4)) == 255);  // even a status that is stuck at 0
    CHECK(a.report(230, sb(0, 4)) >= 64);   // and the safe maximum does not release by itself
    CHECK(a.report(100, sb(0, 4)) == 0);
}

TEST_CASE("actuation: a fast pull presses on the first report that shows it") {
    Actuation a = make_status(kGun);
    CHECK(a.report(0, sb(0, 4)) == 0);
    CHECK(a.report(255, sb(0, 4)) == 255);  // raw jumped before the status caught up
    Actuation b = make_status(kGun);
    CHECK(b.report(0, sb(0, 4)) == 0);
    CHECK(b.report(200, sb(2, 7)) >= 64);  // status snapped in the same report
}

TEST_CASE("actuation: feedback presses a zone into the resistance and does not chatter") {
    Actuation a = make_status(kMelee);  // position 4
    CHECK(a.report(125, sb(0, 4)) == 0);
    CHECK(a.report(140, sb(1, 5)) >= 64);
    CHECK(a.report(138, sb(1, 4)) >= 64);  // zone flickers back, raw barely moved
    CHECK(a.report(135, sb(1, 4)) == 0);   // really released
}

TEST_CASE("actuation: status_zones sets how far into the resistance the press sits") {
    ActuationConfig c = status_cfg();
    c.status_zones = 2;
    Actuation a = make_status(kMelee, c);
    CHECK(a.report(150, sb(1, 5)) == 0);
    CHECK(a.report(170, sb(1, 6)) >= 64);
    ActuationConfig d = status_cfg();
    d.status_zones = 0;
    Actuation b = make_status(kMelee, d);
    CHECK(b.report(125, sb(1, 4)) >= 64);
}

TEST_CASE("actuation: slope and multi-position feedback use their first resisting zone") {
    Actuation s = make_status(TriggerSlope{3, 8, 2, 6});
    CHECK(s.report(100, sb(0, 3)) == 0);
    CHECK(s.report(110, sb(1, 4)) >= 64);
    TriggerMultiFeedback m;
    m.strengths = {0, 0, 0, 5, 5, 5, 0, 0, 0, 0};
    Actuation a = make_status(m);
    CHECK(a.report(100, sb(0, 3)) == 0);
    CHECK(a.report(110, sb(1, 4)) >= 64);
}

TEST_CASE("actuation: the idle byte means the effect is not applied yet, so the raw mapping decides") {
    Actuation a = make_status(kGun);
    CHECK(a.report(150, 0x09) == 0);
    CHECK(a.report(191, 0x09) >= 64);  // raw press point of weapon 4..6
}

TEST_CASE("actuation: a status that stays at zero under pull falls back to raw, and recovers") {
    Actuation a = make_status(kGun);
    for (int i = 0; i < 249; ++i) CHECK(a.report(150, 0x00) == 0);
    CHECK(a.method() == ActuationMethod::Status);
    CHECK(a.report(150, 0x00) == 0);
    CHECK(a.method() == ActuationMethod::Raw);
    CHECK(a.report(191, 0x00) >= 64);  // raw press point
    CHECK(a.report(100, 0x00) == 0);   // raw release point 119
    CHECK(a.report(150, sb(1, 5)) == 0);
    CHECK(a.method() == ActuationMethod::Status);  // a real status byte came back
}

TEST_CASE("actuation: a trigger at rest does not count toward the implausible status") {
    Actuation a = make_status(kGun);
    for (int i = 0; i < 1000; ++i) a.report(0, 0x00);
    CHECK(a.method() == ActuationMethod::Status);
}

TEST_CASE("actuation: raw and off modes ignore the status byte") {
    ActuationConfig c = status_cfg();
    c.mode = ActuationMode::Raw;
    Actuation a = make_status(kGun, c);
    CHECK(a.method() == ActuationMethod::Raw);
    CHECK(a.report(200, sb(0, 4)) >= 64);  // raw press 191
    ActuationConfig d = status_cfg();
    d.mode = ActuationMode::Off;
    Actuation b = make_status(kGun, d);
    CHECK(b.method() == ActuationMethod::Passthrough);
    CHECK(b.report(120, sb(2, 7)) == 120);
}

TEST_CASE("actuation: vibration and Off stay passthrough in status mode") {
    Actuation a = make_status(TriggerVibration{2, 5, 30});
    CHECK(a.method() == ActuationMethod::Passthrough);
    CHECK(a.report(77, sb(0, 2)) == 77);
}

TEST_CASE("actuation: status press value scales from the raw value at the press") {
    Actuation a = make_status(kGun);
    CHECK(a.report(200, sb(2, 7)) == 64);
    CHECK(a.report(255, sb(2, 7)) == 255);
    const int mid = a.report(228, sb(2, 7));
    CHECK(mid > 64);
    CHECK(mid < 255);
}

TEST_CASE("actuation: status mode keeps the mid-pull rules") {
    Actuation a = make_status(kGun);
    CHECK(a.report(210, sb(2, 7)) > 0);
    a.set_effect(TriggerOff{}, status_cfg());
    CHECK(a.report(210, 0x09) == 210);  // still down, no release
    Actuation b = make_status(kGun);
    CHECK(b.report(150, sb(1, 5)) == 0);
    b.set_effect(TriggerOff{}, status_cfg());
    CHECK(b.report(150, 0x09) == 0);  // reload with the finger down: no fresh press
    CHECK(b.report(10, 0x09) == 10);
    Actuation c = make_status(kGun);
    CHECK(c.report(210, sb(2, 7)) > 0);
    c.set_effect(kMelee, status_cfg());
    CHECK(c.report(210, sb(1, 7)) > 0);  // swapped to melee, still deep in it
}

TEST_CASE("actuation: every valid effect fires on a slow full pull even if the status never moves") {
    const auto pull = [](Actuation a) {
        int last = 0;
        for (int v = 0; v <= 255; ++v) last = a.report(static_cast<std::uint8_t>(v), 0x00);
        return last;
    };
    for (int s = 2; s <= 7; ++s)
        for (int e = s + 1; e <= 8; ++e)
            CHECK(pull(make_status(TriggerWeapon{static_cast<std::uint8_t>(s), static_cast<std::uint8_t>(e), 8})) == 255);
    for (int p = 0; p <= 9; ++p) CHECK(pull(make_status(TriggerFeedback{static_cast<std::uint8_t>(p), 8})) == 255);
    for (int sp = 0; sp <= 8; ++sp) CHECK(pull(make_status(TriggerSlope{static_cast<std::uint8_t>(sp), 9, 1, 8})) == 255);
}

TEST_CASE("actuation: travel summary records raw ranges per status and zone, once per effect") {
    Actuation a = make_status(kGun);
    CHECK_FALSE(a.take_travel().has_value());
    for (int v = 0; v <= 255; ++v) {
        const int st = v < 121 ? 0 : v < 228 ? 1 : 2;
        const int zone = std::min(9, (v + 25) / 36);
        a.report(static_cast<std::uint8_t>(v), sb(st, zone));
    }
    for (int i = 0; i < 100; ++i) a.report(255, sb(2, 7));
    const auto t = a.take_travel();
    REQUIRE(t.has_value());
    CHECK(t->by_status[1].min == 121);
    CHECK(t->by_status[1].max == 227);
    CHECK(t->by_status[2].min == 228);
    CHECK(t->by_zone[4].min == 119);
    const std::string text = describe_travel(*t);
    CHECK(text.find("status 1: raw 121-227") != std::string::npos);
    CHECK(text.find("zone 4:") != std::string::npos);
    CHECK_FALSE(a.take_travel().has_value());  // once
    a.set_effect(TriggerWeapon{3, 5, 4}, status_cfg());  // a new effect starts over
    CHECK_FALSE(a.take_travel().has_value());
}

TEST_CASE("actuation: setting the same effect again keeps the press and the travel counts") {
    Actuation a = make_status(kGun);
    CHECK(a.report(205, sb(2, 7)) >= 64);
    a.set_effect(kGun, status_cfg());
    CHECK(a.report(150, sb(2, 5)) >= 64);
}
