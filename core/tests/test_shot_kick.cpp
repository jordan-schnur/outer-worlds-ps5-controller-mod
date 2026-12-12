#include "doctest.h"

// MSVC needs the complete stream type when a std::string is compared in a
// CHECK; doctest only forward-declares it, and gcc and clang let that pass.
#include <ostream>
#include <string>

#include <cmath>
#include <atomic>
#include <limits>
#include <thread>
#include <utility>

#include "ow2ds/config.h"
#include "ow2ds/settings.h"
#include "ow2ds/shot_kick.h"
#include "ow2ds/trigger_feel_tuning.h"
#include "ow2ds/trigger_program.h"

using namespace ow2ds;

namespace {

FeelSpec spec(FeelMode m, int interval = 0, int count = 0) {
    FeelSpec s;
    s.mode = m;
    s.shot_interval_ms = static_cast<std::uint16_t>(interval);
    s.burst_count = static_cast<std::uint8_t>(count);
    return s;
}

// Peak of the train's signal over [from, to) seconds.
float peak(const ShotTrain& t, double from, double to) {
    float p = 0.0f;
    for (double s = from; s < to; s += 1.0 / 3000.0) p = std::max(p, std::fabs(shot_kick_sample(t, s)));
    return p;
}

ShotInputs inputs(const FeelSpec& s) {
    ShotInputs in;
    in.feel = s;
    in.has_feel = true;
    in.allowed = true;
    return in;
}

int kicks_between(const ShotTrain& t, double from, double to) {
    int n = 0;
    int last = -1;
    for (double s = from; s < to; s += 1.0 / 3000.0) {
        const int k = kick_index_at(t, s);
        if (k >= 0 && k != last) ++n;
        if (k >= 0) last = k;
    }
    return n;
}

}  // namespace

TEST_CASE("shot kick: semi-automatic kicks once at the press") {
    const auto t = shot_train(spec(FeelMode::SemiAutomatic), ShotEdge::Press, 10.0, ShotKickTuning{});
    REQUIRE(t.has_value());
    CHECK(t->start == 10.0);
    CHECK(shot_kick_sample(*t, 9.999) == 0.0f);
    CHECK(peak(*t, 10.0, 10.04) > 0.1f);  // felt from the press
    CHECK(peak(*t, 10.0, 10.0015) > 0.0f);  // within a couple of ms: no slow attack
    CHECK(kicks_between(*t, 10.0, 11.0) == 1);
    CHECK(peak(*t, 10.1, 11.0) == 0.0f);
}

TEST_CASE("shot kick: automatic kicks per round while held, stops at release") {
    auto t = shot_train(spec(FeelMode::Automatic, 100), ShotEdge::Press, 0.0, ShotKickTuning{});
    REQUIRE(t.has_value());
    CHECK(t->count < 0);
    CHECK(kicks_between(*t, 0.0, 0.95) == 10);
    t->stop = 0.35;  // released
    CHECK(kicks_between(*t, 0.0, 2.0) == 4);  // 0, 100, 200, 300 ms
}

TEST_CASE("shot kick: a kick that started before the release plays out") {
    auto t = shot_train(spec(FeelMode::Automatic, 100), ShotEdge::Press, 0.0, ShotKickTuning{});
    REQUIRE(t.has_value());
    t->stop = 0.005;
    CHECK(peak(*t, 0.01, 0.03) > 0.0f);
}

TEST_CASE("shot kick: automatic without an interval uses the program's default") {
    const auto t = shot_train(spec(FeelMode::Automatic), ShotEdge::Press, 0.0, ShotKickTuning{});
    REQUIRE(t.has_value());
    CHECK(t->interval_ms == feel::kDefaultAutoIntervalMs);
}

TEST_CASE("shot kick: a held automatic stops kicking after the program's 5 s") {
    const auto t = shot_train(spec(FeelMode::Automatic, 100), ShotEdge::Press, 0.0, ShotKickTuning{});
    REQUIRE(t.has_value());
    CHECK(peak(*t, 4.9, 4.94) > 0.0f);  // still kicking just before
    CHECK(peak(*t, 5.0, 7.0) == 0.0f);
}

TEST_CASE("shot kick: burst plays its rounds even if released early") {
    ShotTracker tr(ShotKickTuning{.enabled = true});
    ShotInputs in = inputs(spec(FeelMode::Burst, 80, 3));
    tr.update(in);  // baseline
    in.presses = 1;
    in.pressed_at = 1.0;
    in.firing = true;
    const auto t = tr.update(in);
    REQUIRE(t.has_value());
    CHECK(t->count == 3);
    in.releases = 1;  // let go after 30 ms, inside the burst
    in.released_at = 1.03;
    in.firing = false;
    in.now = 1.03;
    CHECK_FALSE(tr.update(in).has_value());  // the train is left as it was
    CHECK(kicks_between(*t, 1.0, 2.0) == 3);
}

TEST_CASE("shot kick: charge kicks at the release, not the press") {
    const ShotKickTuning k;
    CHECK_FALSE(shot_train(spec(FeelMode::Charge), ShotEdge::Press, 0.0, k).has_value());
    const auto t = shot_train(spec(FeelMode::Charge), ShotEdge::Release, 2.0, k);
    REQUIRE(t.has_value());
    CHECK(kicks_between(*t, 0.0, 3.0) == 1);
    CHECK(t->start == 2.0);
    const auto b = shot_train(spec(FeelMode::BurstCharge, 80, 3), ShotEdge::Release, 0.0, k);
    REQUIRE(b.has_value());
    CHECK(kicks_between(*b, 0.0, 1.0) == 3);
}

TEST_CASE("shot kick: melee and the release of a gun do not kick") {
    const ShotKickTuning k;
    CHECK_FALSE(shot_train(spec(FeelMode::Melee), ShotEdge::Press, 0.0, k).has_value());
    CHECK_FALSE(shot_train(spec(FeelMode::SemiAutomatic), ShotEdge::Release, 0.0, k).has_value());
    CHECK_FALSE(shot_train(spec(FeelMode::Automatic), ShotEdge::Release, 0.0, k).has_value());
}

TEST_CASE("shot kick: strength, frequency and length from the weapon") {
    ShotKickTuning k;
    k.gain = 0.6f;
    k.floor = 0.0f;
    FeelSpec s = spec(FeelMode::SemiAutomatic);
    s.kick_amplitude = 8;
    s.kick_frequency = 60;
    s.kick_ms = 50;
    const auto strong = shot_train(s, ShotEdge::Press, 0.0, k);
    s.kick_amplitude = 2;
    const auto weak = shot_train(s, ShotEdge::Press, 0.0, k);
    REQUIRE(strong.has_value());
    REQUIRE(weak.has_value());
    CHECK(strong->amplitude == doctest::Approx(0.6f));
    CHECK(weak->amplitude == doctest::Approx(0.15f));
    CHECK(strong->hz == doctest::Approx(60.0f));
    CHECK(strong->length_ms == doctest::Approx(50.0f));
    CHECK(peak(*strong, 0.0, 0.1) <= 0.6f + 1e-6f);
    CHECK(peak(*strong, 0.051, 0.1) == 0.0f);
    // Defaults when the line has no per-weapon numbers: the program's kick.
    const auto d = shot_train(spec(FeelMode::SemiAutomatic), ShotEdge::Press, 0.0, k);
    REQUIRE(d.has_value());
    CHECK(d->amplitude == doctest::Approx(0.6f * feel::kKickAmplitude / 8.0f));
    CHECK(d->hz == doctest::Approx(static_cast<float>(feel::kKickFrequency)));
    CHECK(d->length_ms == doctest::Approx(static_cast<float>(feel::kKickMs)));
}

TEST_CASE("shot kick: a kick is never longer than most of the round interval") {
    FeelSpec s = spec(FeelMode::Automatic, 50);
    s.kick_ms = 80;
    const auto t = shot_train(s, ShotEdge::Press, 0.0, ShotKickTuning{});
    REQUIRE(t.has_value());
    CHECK(t->length_ms <= 40.0f);
    CHECK(kicks_between(*t, 0.0, 0.49) == 10);
}

TEST_CASE("shot kick: the duck window covers the kicks and a tail for the late sound") {
    ShotKickTuning k;
    k.duck_tail_ms = 150.0f;
    auto t = shot_train(spec(FeelMode::SemiAutomatic), ShotEdge::Press, 1.0, k);
    REQUIRE(t.has_value());
    CHECK_FALSE(shot_duck_window(*t, 0.99));
    CHECK(shot_duck_window(*t, 1.0));
    CHECK(shot_duck_window(*t, 1.0 + 0.035 + 0.14));
    CHECK_FALSE(shot_duck_window(*t, 1.0 + 0.035 + 0.16));
    auto a = shot_train(spec(FeelMode::Automatic, 100), ShotEdge::Press, 0.0, k);
    REQUIRE(a.has_value());
    CHECK(shot_duck_window(*a, 3.0));  // still held
    a->stop = 0.35;
    CHECK(shot_duck_window(*a, 0.3 + 0.035 + 0.1));
    CHECK_FALSE(shot_duck_window(*a, 0.6));
}

TEST_CASE("shot kick: an empty train is silent") {
    const ShotTrain t;
    CHECK(shot_kick_sample(t, 0.0) == 0.0f);
    CHECK(shot_kick_sample(t, 100.0) == 0.0f);
    CHECK_FALSE(shot_duck_window(t, 0.0));
}

TEST_CASE("shot kick: the shared box never hands a torn train across threads") {
    ShotTrainBox box;
    std::atomic<bool> done{false};
    std::thread writer([&] {
        for (std::uint32_t i = 1; i <= 200000; ++i) {
            ShotTrain t;
            t.id = i;
            t.count = static_cast<std::int32_t>(i);
            t.start = i;
            t.stop = i * 2.0;
            t.interval_ms = static_cast<std::int32_t>(i);
            t.hz = static_cast<float>(i % 1000);
            t.amplitude = static_cast<float>(i % 1000);
            t.length_ms = static_cast<float>(i % 1000);
            t.duck_tail_ms = static_cast<float>(i % 1000);
            box.store(t);
        }
        done = true;
    });
    int torn = 0;
    int reads = 0;
    auto check = [&](const ShotTrain& t) {
        ++reads;
        const auto i = t.id;
        const auto small = static_cast<float>(i % 1000);
        const bool whole = t.count == static_cast<std::int32_t>(i) && t.start == i &&
                           t.stop == i * 2.0 && t.interval_ms == static_cast<std::int32_t>(i) &&
                           t.hz == small && t.amplitude == small && t.length_ms == small &&
                           t.duck_tail_ms == small;
        torn += whole ? 0 : 1;
    };
    while (!done) {
        ShotTrain t;
        if (box.load(t) && t.id != 0) check(t);
    }
    writer.join();
    // With the writer gone a read must succeed and hold the last train, so a
    // load() that always failed cannot pass.
    ShotTrain last;
    REQUIRE(box.load(last));
    CHECK(last.id == 200000);
    check(last);
    CHECK(torn == 0);
    CHECK(reads > 0);
}

TEST_CASE("shot kick: the shared box hands a train across whole") {
    ShotTrainBox box;
    ShotTrain t;
    CHECK(box.load(t));  // an empty box reads the empty train
    CHECK(t.id == 0);
    ShotTrain w = *shot_train(spec(FeelMode::Burst, 80, 3), ShotEdge::Press, 4.5, ShotKickTuning{});
    w.id = 7;
    box.store(w);
    REQUIRE(box.load(t));
    CHECK(t == w);
}

TEST_CASE("shot kick: latency statistics") {
    LatencyStat s;
    CHECK(s.take().count == 0);
    s.add(0.004);
    s.add(0.010);
    s.add(-1.0);  // a clock that went backwards is not a latency
    s.add(std::numeric_limits<double>::quiet_NaN());
    const LatencyStat::Summary r = s.take();
    CHECK(r.count == 2);
    CHECK(r.mean_ms == doctest::Approx(7.0));
    CHECK(r.max_ms == doctest::Approx(10.0));
    CHECK(s.take().count == 0);
}

TEST_CASE("shot kick: the trigger program counts fire and release edges") {
    TriggerProgram p;
    p.set_base(TriggerWeapon{4, 6, 4}, false);
    p.set_feel(spec(FeelMode::Charge), 1.0f, false);
    CHECK(p.presses() == 0);
    p.on_report(true, 1.0);
    CHECK(p.presses() == 1);
    CHECK(p.pressed_at() == 1.0);
    p.on_report(false, 1.5);
    CHECK(p.releases() == 1);
    CHECK(p.released_at() == 1.5);
    // With the base Off (empty, reload, holstered, paused) presses do not count.
    p.set_base(TriggerOff{}, false);
    p.on_report(true, 2.0);
    CHECK(p.presses() == 1);
}

TEST_CASE("shot kick: settings") {
    Config c;
    CHECK(assign_setting(c, "haptics.shot_kick", "off"));
    CHECK_FALSE(c.haptics_shot_kick.enabled);
    CHECK(assign_setting(c, "haptics.shot_kick_gain", "0.5"));
    CHECK(c.haptics_shot_kick.gain == doctest::Approx(0.5f));
    CHECK(assign_setting(c, "haptics.shot_kick_duck_ms", "120"));
    CHECK(c.haptics_shot_kick.duck_tail_ms == doctest::Approx(120.0f));
    CHECK_FALSE(assign_setting(c, "haptics.shot_kick_gain", "5"));
}

TEST_CASE("shot kick: the tracker starts trains on new edges only") {
    ShotTracker tr(ShotKickTuning{.enabled = true});
    ShotInputs in = inputs(spec(FeelMode::SemiAutomatic));
    // Edges counted before the tracker first looked (an earlier connection)
    // are history, not presses.
    in.presses = 5;
    in.releases = 5;
    CHECK_FALSE(tr.update(in).has_value());
    in.presses = 6;
    in.pressed_at = 2.0;
    in.firing = true;
    in.now = 2.002;
    const auto t = tr.update(in);
    REQUIRE(t.has_value());
    CHECK(t->start == 2.0);
    CHECK(t->id == 1);
    CHECK_FALSE(tr.update(in).has_value());  // nothing new
}

TEST_CASE("shot kick: the tracker stops an automatic at the release or when firing ends") {
    ShotTracker tr(ShotKickTuning{.enabled = true});
    ShotInputs in = inputs(spec(FeelMode::Automatic, 100));
    tr.update(in);
    in.presses = 1;
    in.pressed_at = 1.0;
    in.firing = true;
    REQUIRE(tr.update(in).has_value());
    in.releases = 1;
    in.released_at = 1.25;
    in.firing = false;
    const auto stopped = tr.update(in);
    REQUIRE(stopped.has_value());
    CHECK(stopped->stop == 1.25);
    CHECK(stopped->id == 1);
    // Firing ends without a release: the base went Off (the magazine ran dry).
    in.presses = 2;
    in.pressed_at = 3.0;
    in.firing = true;
    REQUIRE(tr.update(in).has_value());
    in.firing = false;
    in.now = 3.4;
    const auto off = tr.update(in);
    REQUIRE(off.has_value());
    CHECK(off->stop == 3.4);
}

TEST_CASE("shot kick: a press and its release in one tick give one kick of an automatic") {
    ShotTracker tr(ShotKickTuning{.enabled = true});
    ShotInputs in = inputs(spec(FeelMode::Automatic, 100));
    tr.update(in);
    in.presses = 1;
    in.pressed_at = 1.0;
    in.releases = 1;
    in.released_at = 1.002;
    const auto t = tr.update(in);
    REQUIRE(t.has_value());
    CHECK(t->stop == 1.002);
    CHECK(kicks_between(*t, 1.0, 2.0) == 1);
}

TEST_CASE("shot kick: nothing starts when not allowed, and a running train stops") {
    ShotTracker tr(ShotKickTuning{.enabled = true});
    ShotInputs in = inputs(spec(FeelMode::Automatic, 100));
    tr.update(in);
    in.allowed = false;  // paused, effects off or the game's vibration off
    in.presses = 1;
    in.pressed_at = 1.0;
    in.firing = true;
    CHECK_FALSE(tr.update(in).has_value());
    in.allowed = true;
    in.presses = 2;
    in.pressed_at = 2.0;
    REQUIRE(tr.update(in).has_value());
    in.allowed = false;  // a menu opens while the trigger is held
    in.now = 2.3;
    const auto t = tr.update(in);
    REQUIRE(t.has_value());
    CHECK(t->stop == 2.3);
    CHECK(peak(*t, 2.4, 5.0) == 0.0f);
}

TEST_CASE("shot kick: off, or no triggerfeel line, never kicks") {
    ShotTracker off(ShotKickTuning{.enabled = false});
    ShotInputs in = inputs(spec(FeelMode::SemiAutomatic));
    off.update(in);
    in.presses = 1;
    CHECK_FALSE(off.update(in).has_value());
    ShotTracker tr(ShotKickTuning{.enabled = true});
    in = inputs(spec(FeelMode::SemiAutomatic));
    in.has_feel = false;
    tr.update(in);
    in.presses = 1;
    CHECK_FALSE(tr.update(in).has_value());
}

TEST_CASE("shot kick: the player plays a new train from its start, whole") {
    ShotPlayer p;
    ShotTrain t = *shot_train(spec(FeelMode::SemiAutomatic), ShotEdge::Press, 1.0, ShotKickTuning{});
    t.id = 1;
    // Seen 6 ms after the press: the delay is reported and the kick shifted.
    CHECK(p.offer(t, 1.006) == doctest::Approx(0.006));
    CHECK(p.sample(1.006) == 0.0f);  // its first sample is 0 by the sine
    CHECK(std::fabs(p.sample(1.006 + 0.006)) > 0.05f);
    CHECK(p.duck(1.006));
    CHECK(p.offer(t, 1.02) < 0.0);  // the same train again: nothing new
}

TEST_CASE("shot kick: a new train waits for the playing kick to end") {
    ShotPlayer p;
    FeelSpec s = spec(FeelMode::SemiAutomatic);
    ShotTrain a = *shot_train(s, ShotEdge::Press, 1.0, ShotKickTuning{});
    a.id = 1;
    p.offer(a, 1.0);
    ShotTrain b = *shot_train(s, ShotEdge::Press, 1.01, ShotKickTuning{});
    b.id = 2;
    CHECK(p.offer(b, 1.01) < 0.0);  // a is mid-kick
    CHECK(p.train().id == 1);
    CHECK(p.offer(b, 1.04) == doctest::Approx(0.03));  // a has ended
    CHECK(p.train().id == 2);
}

TEST_CASE("shot kick: a stale train is not replayed or timed") {
    ShotPlayer p;
    ShotTrain t = *shot_train(spec(FeelMode::SemiAutomatic), ShotEdge::Press, 1.0, ShotKickTuning{});
    t.id = 1;
    CHECK(p.offer(t, 9.0) < 0.0);  // a new sender finds an old train in the box
    for (double s = 9.0; s < 9.2; s += 0.001) CHECK(p.sample(s) == 0.0f);
}

TEST_CASE("shot kick: an update of the same train applies at once") {
    ShotPlayer p;
    ShotTrain t = *shot_train(spec(FeelMode::Automatic, 100), ShotEdge::Press, 1.0, ShotKickTuning{});
    t.id = 1;
    p.offer(t, 1.0);
    t.stop = 1.15;
    CHECK(p.offer(t, 1.15) < 0.0);
    CHECK(p.train().stop == 1.15);
}

TEST_CASE("shot kick: a train kept by the tracker is not replayed by a restarted sender") {
    ShotTracker tr(ShotKickTuning{.enabled = true});
    ShotInputs in = inputs(spec(FeelMode::Automatic, 100));
    tr.update(in);
    in.presses = 1;
    in.pressed_at = 1.0;
    in.firing = true;
    in.now = 1.0;
    const auto held = tr.update(in);
    REQUIRE(held.has_value());
    in.releases = 1;
    in.released_at = 1.3;
    in.firing = false;
    in.now = 1.3;
    const auto released = tr.update(in);
    REQUIRE(released.has_value());
    // The sender restarts (a reconnection) 2 s later; the box still holds the
    // tracker's last train, and nothing new has been published since.
    in.now = 3.3;
    CHECK_FALSE(tr.update(in).has_value());
    ShotPlayer fresh;
    CHECK(fresh.offer(*released, 3.3) < 0.0);  // not timed as a kick delay
    for (double t = 3.3; t < 4.0; t += 0.001) {
        CHECK(fresh.sample(t) == 0.0f);
        CHECK_FALSE(fresh.duck(t));
    }
}

TEST_CASE("shot kick: the defaults are the values the IC played (T43)") {
    // 2026-12-12 14:02, "Guns feel perfect!": on, gain 0.8, floor 0.6, the
    // shot's sound and the game's rumble silenced for 200 ms after the kicks.
    const ShotKickTuning d = Config{}.haptics_shot_kick;
    CHECK(d.enabled);
    CHECK(d.gain == doctest::Approx(0.8f));
    CHECK(d.floor == doctest::Approx(0.6f));
    CHECK(d.duck_db == doctest::Approx(60.0f));
    CHECK(d.rumble_duck_db == doctest::Approx(60.0f));
    CHECK(d.duck_tail_ms == doctest::Approx(200.0f));
    CHECK(d.min_hz == doctest::Approx(20.0f));
    // The rest of the sender stays as it was: drive = mix, no UI ticks.
    const Config c;
    CHECK(c.haptics_drive == HapticsDrive::Mix);
    CHECK(c.haptics_ring_ms == doctest::Approx(32.0f));
    const BusPlan plan = plan_buses(c);
    CHECK(plan.names == default_probe_buses());
    CHECK(plan.ui == static_cast<std::size_t>(-1));
    CHECK_FALSE(ui_ticks_planned(c));
    // A press kicks at once with no ow2ds.ini at all.
    ShotTracker tr(c.haptics_shot_kick);
    ShotInputs in = inputs(spec(FeelMode::Automatic, 100));
    tr.update(in);
    in.presses = 1;
    in.pressed_at = 1.0;
    in.firing = true;
    const auto t = tr.update(in);
    REQUIRE(t.has_value());
    // No feel table: the program's kick, amplitude 5 of 8, 40 Hz, 35 ms.
    CHECK(t->amplitude == doctest::Approx(0.8f * (0.6f + 0.4f * 5.0f / 8.0f)));
    CHECK(t->hz == doctest::Approx(40.0f));
    CHECK(t->length_ms == doctest::Approx(35.0f));
    CHECK(t->duck_db == doctest::Approx(60.0f));
    CHECK(t->rumble_duck_db == doctest::Approx(60.0f));
    // Settings: a fresh ow2ds.ini writes these.
    for (const auto& [id, text] : {std::pair{"haptics.shot_kick", "on"},
                                   std::pair{"haptics.shot_kick_gain", "0.8"},
                                   std::pair{"haptics.shot_kick_floor", "0.6"},
                                   std::pair{"haptics.shot_kick_duck_db", "60"},
                                   std::pair{"haptics.shot_kick_rumble_duck_db", "60"},
                                   std::pair{"haptics.shot_kick_duck_ms", "200"}}) {
        const SettingDef* def = find_setting(id);
        REQUIRE(def != nullptr);
        CHECK_MESSAGE(def->default_text == text, id);
    }
}

TEST_CASE("shot kick: UI ticks are planned exactly when the bus plan has the UI bus") {
    Config c;
    for (const HapticsMode mode : {HapticsMode::Audio, HapticsMode::Classic}) {
        for (const HapticsDrive drive : {HapticsDrive::Mix, HapticsDrive::Buses}) {
            for (const bool ui : {true, false}) {
                c.haptics_mode = mode;
                c.haptics_drive = drive;
                c.haptics_ui_ticks.enabled = ui;
                CHECK(ui_ticks_planned(c) == (plan_buses(c).ui != static_cast<std::size_t>(-1)));
            }
        }
    }
}

TEST_CASE("shot kick: a level floor lifts the light weapons") {
    FeelSpec light = spec(FeelMode::SemiAutomatic);
    light.kick_amplitude = 2;
    FeelSpec hard = light;
    hard.kick_amplitude = 8;
    ShotKickTuning t;
    t.gain = 0.6f;
    t.floor = 0.0f;  // floor 0: gain * a / 8, as before T40
    CHECK(shot_train(light, ShotEdge::Press, 0.0, t)->amplitude == doctest::Approx(0.15f));
    t.gain = 1.0f;
    t.floor = 0.5f;
    // floor + (1 - floor) * a / 8, all times the gain.
    CHECK(shot_train(light, ShotEdge::Press, 0.0, t)->amplitude == doctest::Approx(0.625f));
    CHECK(shot_train(hard, ShotEdge::Press, 0.0, t)->amplitude == doctest::Approx(1.0f));
}

TEST_CASE("shot kick: a lowest frequency raises the weapon's kick, off by default") {
    FeelSpec s = spec(FeelMode::SemiAutomatic);
    s.kick_frequency = 36;
    ShotKickTuning t;
    CHECK(shot_train(s, ShotEdge::Press, 0.0, t)->hz == doctest::Approx(36.0f));
    t.min_hz = 70.0f;
    CHECK(shot_train(s, ShotEdge::Press, 0.0, t)->hz == doctest::Approx(70.0f));
    s.kick_frequency = 120;
    CHECK(shot_train(s, ShotEdge::Press, 0.0, t)->hz == doctest::Approx(120.0f));
}

TEST_CASE("shot kick: the train carries the duck depths") {
    ShotKickTuning t;
    t.duck_db = 30.0f;
    t.rumble_duck_db = 12.0f;
    const auto tr = shot_train(spec(FeelMode::SemiAutomatic), ShotEdge::Press, 0.0, t);
    CHECK(tr->duck_db == doctest::Approx(30.0f));
    CHECK(tr->rumble_duck_db == doctest::Approx(12.0f));
}

TEST_CASE("shot kick: the box carries every field") {
    ShotTrain t;
    t.id = 7;
    t.count = 3;
    t.start = 1.25;
    t.stop = 2.5;
    t.interval_ms = 60;
    t.hz = 58.0f;
    t.amplitude = 0.4f;
    t.length_ms = 36.0f;
    t.duck_tail_ms = 120.0f;
    t.duck_db = 60.0f;
    t.rumble_duck_db = 18.0f;
    ShotTrainBox box;
    box.store(t);
    ShotTrain out;
    REQUIRE(box.load(out));
    CHECK(out == t);
}

TEST_CASE("shot kick: new tuning applies to the next train, live") {
    ShotKickTuning t;
    t.enabled = true;
    t.floor = 0.0f;
    ShotTracker tr(t);
    ShotInputs in = inputs(spec(FeelMode::SemiAutomatic));
    tr.update(in);
    t.gain = 1.0f;
    t.duck_tail_ms = 300.0f;
    tr.set_tuning(t);
    in.presses = 1;
    in.pressed_at = 1.0;
    const auto train = tr.update(in);
    REQUIRE(train.has_value());
    CHECK(train->amplitude == doctest::Approx(0.625f));  // default amplitude 5 at gain 1
    CHECK(train->duck_tail_ms == doctest::Approx(300.0f));
}

TEST_CASE("shot kick: turning it off live stops a running train and starts no more") {
    ShotKickTuning t;
    t.enabled = true;
    ShotTracker tr(t);
    ShotInputs in = inputs(spec(FeelMode::Automatic, 100));
    tr.update(in);
    in.presses = 1;
    in.pressed_at = 1.0;
    in.firing = true;
    in.now = 1.0;
    REQUIRE(tr.update(in).has_value());
    t.enabled = false;
    tr.set_tuning(t);
    in.now = 1.3;
    const auto stopped = tr.update(in);
    REQUIRE(stopped.has_value());
    CHECK(stopped->stop == doctest::Approx(1.3));
    in.presses = 2;
    in.pressed_at = 2.0;
    in.now = 2.0;
    CHECK_FALSE(tr.update(in).has_value());
    // Back on: a press from while it was off is not replayed, the next one kicks.
    t.enabled = true;
    tr.set_tuning(t);
    in.now = 2.1;
    CHECK_FALSE(tr.update(in).has_value());
    in.presses = 3;
    in.pressed_at = 2.2;
    in.now = 2.2;
    CHECK(tr.update(in).has_value());
}

TEST_CASE("shot kick: the tracker's inputs come from the fire trigger's program") {
    TriggerProgram p;
    p.set_base(TriggerWeapon{4, 6, 4}, false);
    p.set_feel(spec(FeelMode::Automatic, 100), 1.0f, false);
    p.on_report(true, 1.0);
    const ShotInputs in = shot_inputs(p, true, 1.01);
    CHECK(in.presses == 1);
    CHECK(in.pressed_at == 1.0);
    CHECK(in.firing);
    CHECK(in.has_feel);
    CHECK(in.feel.mode == FeelMode::Automatic);
    CHECK(in.allowed);
    CHECK(in.now == 1.01);
}

TEST_CASE("shot kick: the new settings, live") {
    Config c;
    CHECK(assign_setting(c, "haptics.shot_kick_floor", "0.5"));
    CHECK(c.haptics_shot_kick.floor == doctest::Approx(0.5f));
    CHECK(assign_setting(c, "haptics.shot_kick_min_hz", "70"));
    CHECK(c.haptics_shot_kick.min_hz == doctest::Approx(70.0f));
    CHECK(assign_setting(c, "haptics.shot_kick_duck_db", "60"));
    CHECK(c.haptics_shot_kick.duck_db == doctest::Approx(60.0f));
    CHECK(assign_setting(c, "haptics.shot_kick_rumble_duck_db", "12"));
    CHECK(c.haptics_shot_kick.rumble_duck_db == doctest::Approx(12.0f));
    for (const char* id : {"haptics.shot_kick", "haptics.shot_kick_gain", "haptics.shot_kick_floor",
                           "haptics.shot_kick_min_hz", "haptics.shot_kick_duck_ms",
                           "haptics.shot_kick_duck_db", "haptics.shot_kick_rumble_duck_db"}) {
        const SettingDef* d = find_setting(id);
        REQUIRE(d != nullptr);
        CHECK(d->apply == SettingApply::Live);
    }
}
