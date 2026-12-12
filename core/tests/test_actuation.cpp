#include "doctest.h"

#include "ow2ds/actuation.h"

#include <cstdint>

using namespace ow2ds;

namespace {

// Weapon 4..6 with the defaults: start zone 4 = 102, end zone 6 = 153.
const TriggerArgs kGun = TriggerWeapon{4, 6, 4};
const TriggerArgs kMelee = TriggerFeedback{4, 2};

Actuation make(const TriggerArgs& e, const ActuationConfig& c = {}) {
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
    ActuationConfig c;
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
    ActuationConfig c;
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
    ActuationConfig c;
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
    ActuationConfig c;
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
    a.set_effect(TriggerOff{}, {});
    CHECK(a.report(200) == 200);
    CHECK(a.report(120) == 120);
    CHECK(a.report(0) == 0);
}

TEST_CASE("actuation: effect to Off while held but unpressed does not press the game") {
    Actuation a = make(kGun);
    CHECK(a.report(120) == 0);  // in the click, game told released
    a.set_effect(TriggerOff{}, {});
    // A reload begins with the finger down: raw must not appear as a press.
    CHECK(a.report(120) == 0);
    CHECK(a.report(60) == 0);
    CHECK(a.report(25) == 25);  // finger lifted below the game threshold: passthrough resumes
    CHECK(a.report(200) == 200);
}

TEST_CASE("actuation: suppression ends with the finger, never sticks") {
    Actuation a = make(kGun);
    a.report(120);
    a.set_effect(TriggerOff{}, {});
    CHECK(a.report(120) == 0);
    CHECK(a.report(0) == 0);
    CHECK(a.report(255) == 255);
}

TEST_CASE("actuation: Off to weapon while the game sees a press stays pressed above the release point") {
    Actuation a;
    CHECK(a.report(130) == 130);  // passthrough, game is pressed
    a.set_effect(kGun, {});
    CHECK(a.report(130) >= 64);  // between release (102) and press (153): no release
    CHECK(a.report(101) == 0);
}

TEST_CASE("actuation: Off to weapon below the release point releases") {
    Actuation a;
    CHECK(a.report(60) == 60);
    a.set_effect(kGun, {});
    CHECK(a.report(60) == 0);
}

TEST_CASE("actuation: weapon to weapon mid-pull keeps a pressed trigger pressed") {
    Actuation a = make(kGun);
    CHECK(a.report(200) > 0);
    a.set_effect(TriggerWeapon{3, 5, 4}, {});  // press 127, release 76
    CHECK(a.report(200) > 0);
    CHECK(a.report(80) > 0);
    CHECK(a.report(75) == 0);
}

TEST_CASE("actuation: weapon to weapon with a later press releases only below the new release point") {
    Actuation a = make(TriggerWeapon{2, 3, 4});  // press 76, release 51
    CHECK(a.report(100) > 0);
    a.set_effect(kGun, {});  // press 153, release 102
    CHECK(a.report(100) == 0);  // below the new release point
}

TEST_CASE("actuation: identical effect again does not disturb the press") {
    Actuation a = make(kGun);
    CHECK(a.report(130) == 0);
    a.set_effect(kGun, {});
    CHECK(a.report(130) == 0);
    CHECK(a.report(160) > 0);
    a.set_effect(kGun, {});
    CHECK(a.report(130) > 0);
}
