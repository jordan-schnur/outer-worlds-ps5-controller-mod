#include "doctest.h"

#include "ow2ds/trigger_feel_tuning.h"
#include "ow2ds/trigger_program.h"

using namespace ow2ds;

namespace {

const TriggerArgs kGun = TriggerWeapon{4, 6, 4};
const TriggerArgs kLightGun = TriggerWeapon{4, 6, 2};
const TriggerArgs kMelee = TriggerFeedback{4, 2};
const TriggerArgs kOff = TriggerOff{};
const TriggerArgs kKick = TriggerVibration{4, feel::kKickAmplitude, feel::kKickFrequency};
const TriggerArgs kBuzz = TriggerVibration{4, feel::kBuzzAmplitude, feel::kBuzzFrequency};
const TriggerArgs kReleaseCue =
    TriggerVibration{1, feel::kReleaseCueAmplitude, feel::kReleaseCueFrequency};

FeelSpec spec(FeelMode m, int interval = 0, int count = 0, int charge = 0) {
    return FeelSpec{m, static_cast<std::uint16_t>(interval), static_cast<std::uint8_t>(count),
                    static_cast<std::uint16_t>(charge)};
}

TriggerProgram make(const FeelSpec& s, const TriggerArgs& base = kGun, float scale = 1.0f) {
    TriggerProgram p;
    p.set_base(base, false);
    p.set_feel(s, scale, false);
    return p;
}

constexpr double kT0 = 10.0;
double at(int ms) { return kT0 + ms / 1000.0; }

}  // namespace

TEST_CASE("trigger program: without a firing description the base passes through") {
    TriggerProgram p;
    p.set_base(kGun, false);
    CHECK_FALSE(p.active());
    CHECK(p.output(0.0) == kGun);
    CHECK(p.armed() == kGun);
    p.on_report(true, 1.0);
    CHECK(p.output(1.01) == kGun);
    CHECK(p.status_matches(1.01));
    p.on_report(false, 2.0);
    CHECK(p.output(2.0) == kGun);
}

TEST_CASE("trigger program: semi-automatic keeps the game's click and its own slack") {
    TriggerProgram p = make(spec(FeelMode::SemiAutomatic, 200));
    CHECK(p.active());
    CHECK(p.output(kT0) == kGun);
    p.on_report(true, kT0);
    CHECK(p.phase() == TriggerProgram::Phase::Firing);
    for (int ms : {0, 20, 40, 500, 9000}) CHECK(p.output(at(ms)) == kGun);
    p.on_report(false, at(300));
    CHECK(p.phase() == TriggerProgram::Phase::Armed);
    CHECK(p.output(at(300)) == kGun);
}

TEST_CASE("trigger program: automatic has a lighter break and kicks once per round") {
    TriggerProgram p = make(spec(FeelMode::Automatic, 120));
    CHECK(p.armed() == kLightGun);
    CHECK(p.output(kT0) == kLightGun);
    CHECK(p.status_matches(kT0));
    p.on_report(true, kT0);
    CHECK(p.output(at(0)) == kKick);
    CHECK_FALSE(p.status_matches(at(0)));
    CHECK(p.output(at(feel::kKickMs - 1)) == kKick);
    CHECK(p.output(at(feel::kKickMs + 1)) == kOff);  // slack between kicks
    CHECK(p.output(at(119)) == kOff);
    CHECK(p.output(at(120)) == kKick);
    CHECK(p.output(at(240 + 10)) == kKick);
    CHECK(p.output(at(240 + 50)) == kOff);
    // A report repeating the hold changes nothing.
    p.on_report(true, at(250));
    CHECK(p.output(at(360 + 5)) == kKick);
    p.on_report(false, at(400));
    CHECK(p.output(at(400)) == kLightGun);
    CHECK(p.status_matches(at(400)));
}

TEST_CASE("trigger program: automatic above the pulse rate buzzes continuously") {
    TriggerProgram p = make(spec(FeelMode::Automatic, feel::kAutoPulseMinIntervalMs - 1));
    p.on_report(true, kT0);
    for (int ms : {0, 30, 60, 99, 1000, feel::kMaxActiveMs - 1}) CHECK(p.output(at(ms)) == kBuzz);
    p.on_report(false, at(1500));
    CHECK(p.output(at(1500)) == kLightGun);
}

TEST_CASE("trigger program: automatic with no interval uses the default rate") {
    TriggerProgram p = make(spec(FeelMode::Automatic, 0));
    p.on_report(true, kT0);
    CHECK(p.output(at(feel::kDefaultAutoIntervalMs + 1)) == kKick);
    CHECK(p.output(at(feel::kDefaultAutoIntervalMs + feel::kKickMs + 1)) == kOff);
}

TEST_CASE("trigger program: continuous firing stops adding effects after the fatigue limit") {
    TriggerProgram pulsed = make(spec(FeelMode::Automatic, 100));
    pulsed.on_report(true, kT0);
    CHECK(pulsed.output(at(feel::kMaxActiveMs - 100 + 1)) == kKick);
    for (int ms = feel::kMaxActiveMs; ms < feel::kMaxActiveMs + 2000; ms += 7)
        CHECK(pulsed.output(at(ms)) == kOff);
    TriggerProgram fast = make(spec(FeelMode::Automatic, 50));
    fast.on_report(true, kT0);
    CHECK(fast.output(at(feel::kMaxActiveMs + 1)) == kOff);
    // A fresh pull starts again.
    fast.on_report(false, at(8000));
    fast.on_report(true, at(8100));
    CHECK(fast.output(at(8100)) == kBuzz);
}

TEST_CASE("trigger program: burst kicks once per round, then goes slack until release") {
    TriggerProgram p = make(spec(FeelMode::Burst, 80, 3));
    CHECK(p.armed() == kGun);
    p.on_report(true, kT0);
    CHECK(p.output(at(1)) == kKick);
    CHECK(p.output(at(50)) == kOff);
    CHECK(p.output(at(81)) == kKick);
    CHECK(p.output(at(161)) == kKick);
    CHECK(p.output(at(200)) == kOff);
    CHECK(p.output(at(241)) == kOff);  // no fourth round
    CHECK(p.output(at(3000)) == kOff);
    p.on_report(false, at(3000));
    CHECK(p.output(at(3000)) == kGun);
    // Rounds too close to pulse: one buzz for the length of the burst.
    TriggerProgram fast = make(spec(FeelMode::Burst, feel::kMinPulseIntervalMs - 1, 3));
    fast.on_report(true, kT0);
    CHECK(fast.output(at(1)) == kBuzz);
    CHECK(fast.output(at(3 * (feel::kMinPulseIntervalMs - 1) - 1)) == kBuzz);
    CHECK(fast.output(at(3 * (feel::kMinPulseIntervalMs - 1) + 1)) == kOff);
    // Defaults when the game gave nothing.
    TriggerProgram none = make(spec(FeelMode::Burst));
    none.on_report(true, kT0);
    CHECK(none.output(at(feel::kDefaultBurstIntervalMs * (feel::kDefaultBurstCount - 1) + 1)) == kKick);
    CHECK(none.output(at(feel::kDefaultBurstIntervalMs * feel::kDefaultBurstCount + 1)) == kOff);
}

TEST_CASE("trigger program: charge ramps resistance, cues full charge, cues the release") {
    TriggerProgram p = make(spec(FeelMode::Charge, 0, 0, 900));
    CHECK(p.armed() == kGun);
    p.on_report(true, kT0);
    CHECK(p.output(at(0)) == TriggerArgs{TriggerFeedback{6, 1}});
    CHECK(p.output(at(301)) == TriggerArgs{TriggerFeedback{6, 2}});
    CHECK(p.output(at(601)) == TriggerArgs{TriggerFeedback{6, 3}});
    const TriggerArgs cue =
        TriggerVibration{6, feel::kChargeCueAmplitude, feel::kChargeCueFrequency};
    CHECK(p.output(at(900)) == cue);
    CHECK(p.output(at(900 + feel::kChargeCueMs - 1)) == cue);
    CHECK(p.output(at(900 + feel::kChargeCueMs + 1)) ==
          TriggerArgs{TriggerFeedback{6, feel::kChargeMaxStrength}});
    CHECK(p.output(at(feel::kMaxActiveMs + 1)) == kOff);
    p.on_report(false, at(2000));
    CHECK(p.phase() == TriggerProgram::Phase::Released);
    CHECK(p.output(at(2000)) == kReleaseCue);
    CHECK(p.output(at(2000 + feel::kReleaseCueMs + 1)) == kGun);
    CHECK(p.status_matches(at(2000 + feel::kReleaseCueMs + 1)));
    // A new pull during the cue starts a new charge.
    p.on_report(true, at(2010));
    CHECK(p.output(at(2010)) == TriggerArgs{TriggerFeedback{6, 1}});
}

TEST_CASE("trigger program: charge with no charge time ramps gently and gives no ready cue") {
    TriggerProgram p = make(spec(FeelMode::Charge));
    p.on_report(true, kT0);
    CHECK(p.output(at(0)) == TriggerArgs{TriggerFeedback{6, 1}});
    for (int ms = feel::kDefaultChargeMs; ms < feel::kDefaultChargeMs + 200; ms += 5)
        CHECK(p.output(at(ms)) == TriggerArgs{TriggerFeedback{6, feel::kChargeMaxStrength}});
}

TEST_CASE("trigger program: burst-charge ramps, then kicks the burst from the release") {
    TriggerProgram p = make(spec(FeelMode::BurstCharge, 100, 2, 500));
    p.on_report(true, kT0);
    CHECK(p.output(at(0)) == TriggerArgs{TriggerFeedback{6, 1}});
    p.on_report(false, at(1000));
    const TriggerArgs kick1 = TriggerVibration{1, feel::kKickAmplitude, feel::kKickFrequency};
    CHECK(p.output(at(1001)) == kick1);
    CHECK(p.output(at(1050)) == kOff);
    CHECK(p.output(at(1101)) == kick1);
    CHECK(p.output(at(1201)) == kGun);
}

TEST_CASE("trigger program: melee keeps the game's feedback and adds nothing") {
    TriggerProgram p = make(spec(FeelMode::Melee), kMelee);
    CHECK_FALSE(p.active());
    p.on_report(true, kT0);
    for (int ms : {0, 40, 400}) CHECK(p.output(at(ms)) == kMelee);
}

TEST_CASE("trigger program: a release from the game yields at once, mid-kick") {
    TriggerProgram p = make(spec(FeelMode::Automatic, 120));
    p.on_report(true, kT0);
    REQUIRE(p.output(at(5)) == kKick);
    // Reload or empty magazine: the Lua mod sends Off with the finger down.
    p.set_base(kOff, true);
    CHECK_FALSE(p.active());
    CHECK(p.output(at(5)) == kOff);
    CHECK(p.output(at(125)) == kOff);
    // The reload ends while the game sees the trigger up (the actuation holds a
    // finger that stayed down as released): armed again, no kick.
    p.set_base(kGun, false);
    CHECK(p.phase() == TriggerProgram::Phase::Armed);
    CHECK(p.output(at(130)) == kLightGun);
}

TEST_CASE("trigger program: a change while the trigger is down waits slack for a release") {
    SUBCASE("weapon swap: new base") {
        TriggerProgram p = make(spec(FeelMode::Automatic, 120));
        p.on_report(true, kT0);
        p.set_base(TriggerWeapon{3, 5, 6}, true);
        CHECK(p.phase() == TriggerProgram::Phase::Waiting);
        CHECK(p.output(at(5)) == kOff);
        CHECK(p.output(at(125)) == kOff);
        CHECK(p.armed() == TriggerArgs{TriggerWeapon{3, 5, 3}});
        p.on_report(false, at(200));
        CHECK(p.output(at(200)) == TriggerArgs{TriggerWeapon{3, 5, 3}});
    }
    SUBCASE("weapon swap: new firing description") {
        TriggerProgram p = make(spec(FeelMode::Automatic, 120));
        p.on_report(true, kT0);
        p.set_feel(spec(FeelMode::SemiAutomatic, 300), 1.0f, true);
        CHECK(p.output(at(5)) == kOff);
        p.on_report(false, at(200));
        CHECK(p.output(at(200)) == kGun);
    }
    SUBCASE("the same description again changes nothing") {
        TriggerProgram p = make(spec(FeelMode::Automatic, 120));
        p.on_report(true, kT0);
        p.set_feel(spec(FeelMode::Automatic, 120), 1.0f, true);
        p.set_base(kGun, true);
        CHECK(p.output(at(125)) == kKick);
    }
}

TEST_CASE("trigger program: clearing the description returns the base at once") {
    TriggerProgram p = make(spec(FeelMode::Automatic, 50));
    p.on_report(true, kT0);
    REQUIRE(p.output(at(5)) == kBuzz);
    p.clear_feel();
    CHECK_FALSE(p.active());
    CHECK(p.output(at(5)) == kGun);
}

TEST_CASE("trigger program: never stiff or buzzing once released") {
    const FeelSpec all[] = {spec(FeelMode::SemiAutomatic, 200), spec(FeelMode::Automatic, 120),
                            spec(FeelMode::Automatic, 40), spec(FeelMode::Burst, 70, 4),
                            spec(FeelMode::Charge, 0, 0, 800), spec(FeelMode::BurstCharge, 90, 3, 600)};
    for (const FeelSpec& s : all) {
        for (int hold : {1, 20, 300, 2000, 9000}) {
            TriggerProgram p = make(s);
            p.on_report(true, kT0);
            p.on_report(false, at(hold));
            // Every release cue is over within a second; then the armed click.
            for (int ms = hold + 1000; ms < hold + 3000; ms += 13) CHECK(p.output(at(ms)) == p.armed());
        }
    }
}

TEST_CASE("trigger program: a new connection drops the hold") {
    TriggerProgram p = make(spec(FeelMode::Automatic, 120));
    p.on_report(true, kT0);
    p.reset_hold();
    CHECK(p.phase() == TriggerProgram::Phase::Armed);
    CHECK(p.output(at(5)) == kLightGun);
    p.on_report(true, at(10));
    CHECK(p.output(at(10)) == kKick);
}

TEST_CASE("trigger program: the strength scale and the caps apply to what it adds") {
    // The base arrives scaled (4 at 0.5 is 2); the lighter break halves it again, never to 0.
    TriggerProgram p = make(spec(FeelMode::Automatic, 120), TriggerWeapon{4, 6, 2}, 0.5f);
    CHECK(p.armed() == TriggerArgs{TriggerWeapon{4, 6, 1}});
    p.on_report(true, kT0);
    CHECK(p.output(at(1)) == TriggerArgs{TriggerVibration{4, 3, feel::kKickFrequency}});
    // The heavy weapon's strength 8 is the game's: the break halves it, the kick is capped.
    TriggerProgram heavy = make(spec(FeelMode::Automatic, 120), TriggerWeapon{4, 6, 8});
    CHECK(heavy.armed() == TriggerArgs{TriggerWeapon{4, 6, 4}});
    // The charge ramp never passes the held-strength cap.
    TriggerProgram charge = make(spec(FeelMode::Charge, 0, 0, 100), TriggerWeapon{4, 6, 8});
    charge.on_report(true, kT0);
    CHECK(charge.output(at(4000)) == TriggerArgs{TriggerFeedback{6, feel::kMaxHeldStrength}});
}

TEST_CASE("trigger program: kicks start no lower than zone 1") {
    TriggerProgram p = make(spec(FeelMode::Automatic, 120), TriggerFeedback{0, 3});
    p.on_report(true, kT0);
    CHECK(p.output(at(1)) ==
          TriggerArgs{TriggerVibration{feel::kMinVibrationZone, feel::kKickAmplitude, feel::kKickFrequency}});
}

TEST_CASE("trigger program: descriptions for the log and the tool") {
    CHECK(describe_trigger(kOff) == "off");
    CHECK(describe_trigger(kGun) == "weapon 4 6 4");
    CHECK(describe_trigger(kKick) == "vibration 4 5 40");
    CHECK(describe_trigger(TriggerFeedback{6, 3}) == "feedback 6 3");
    CHECK(describe_trigger(TriggerSlope{1, 8, 2, 6}) == "slope 1 8 2 6");
    CHECK(describe_trigger(TriggerMultiFeedback{}) == "multifeedback 0 0 0 0 0 0 0 0 0 0");
    CHECK(describe_trigger(TriggerMultiVibration{30, {}}) == "multivibration 30 0 0 0 0 0 0 0 0 0 0");
    CHECK(describe_feel(spec(FeelMode::BurstCharge, 90, 3, 1200)) == "burstcharge 90 3 1200");
    CHECK(describe_feel(spec(FeelMode::Automatic, 100)) == "automatic 100 0 0");
}

namespace {

// A firing description with the per-weapon numbers a feel table supplies.
FeelSpec tuned(FeelMode m, int interval, int amp, int freq, int kick_ms, int strength = 0,
               int start = 0, int end = 0) {
    FeelSpec s = spec(m, interval);
    s.kick_amplitude = static_cast<std::uint8_t>(amp);
    s.kick_frequency = static_cast<std::uint8_t>(freq);
    s.kick_ms = static_cast<std::uint8_t>(kick_ms);
    s.strength = static_cast<std::uint8_t>(strength);
    s.break_start = static_cast<std::uint8_t>(start);
    s.break_end = static_cast<std::uint8_t>(end);
    return s;
}

}  // namespace

TEST_CASE("trigger program: per-weapon kick amplitude, frequency and length") {
    TriggerProgram p = make(tuned(FeelMode::Automatic, 200, 3, 55, 50));
    p.on_report(true, kT0);
    CHECK(p.output(at(1)) == TriggerArgs{TriggerVibration{4, 3, 55}});
    CHECK(p.output(at(49)) == TriggerArgs{TriggerVibration{4, 3, 55}});
    CHECK(p.output(at(51)) == kOff);
    CHECK(p.output(at(201)) == TriggerArgs{TriggerVibration{4, 3, 55}});
}

TEST_CASE("trigger program: per-weapon numbers are bounded") {
    // Amplitude past the cap is capped; a kick shorter than two writes is lengthened,
    // one that would swallow the slack between rounds is shortened.
    TriggerProgram loud = make(tuned(FeelMode::Automatic, 200, 8, 40, 5));
    loud.on_report(true, kT0);
    CHECK(loud.output(at(1)) == TriggerArgs{TriggerVibration{4, feel::kMaxAmplitude, 40}});
    CHECK(loud.output(at(feel::kMinKickMs - 1)) != kOff);
    TriggerProgram longk = make(tuned(FeelMode::Burst, 70, 5, 40, 200));
    longk.on_report(true, kT0);
    CHECK(longk.output(at(70 - feel::kMinKickMs + 1)) == kOff);
    CHECK(longk.output(at(70 - feel::kMinKickMs - 1)) != kOff);
}

TEST_CASE("trigger program: the buzz follows the weapon's kick amplitude") {
    TriggerProgram soft = make(tuned(FeelMode::Automatic, 70, 2, 0, 0));
    soft.on_report(true, kT0);
    const TriggerArgs out = soft.output(at(1));
    const auto* v = std::get_if<TriggerVibration>(&out);
    REQUIRE(v != nullptr);
    CHECK(v->amplitude < feel::kBuzzAmplitude);
    CHECK(v->amplitude >= 1);
}

TEST_CASE("trigger program: a per-weapon break replaces the click's strength and zones") {
    TriggerProgram p = make(tuned(FeelMode::SemiAutomatic, 300, 0, 0, 0, 7, 5, 7));
    CHECK(p.armed() == TriggerArgs{TriggerWeapon{5, 7, 7}});
    CHECK(p.output(kT0) == TriggerArgs{TriggerWeapon{5, 7, 7}});
    // Automatic uses the given strength as it is: the table already chose it.
    TriggerProgram a = make(tuned(FeelMode::Automatic, 100, 0, 0, 0, 3));
    CHECK(a.armed() == TriggerArgs{TriggerWeapon{4, 6, 3}});
    // Zones are kept valid: start 2-7, end past start.
    TriggerProgram z = make(tuned(FeelMode::SemiAutomatic, 300, 0, 0, 0, 4, 9, 3));
    CHECK(z.armed() == TriggerArgs{TriggerWeapon{7, 8, 4}});
    // The strength scale applies to it.
    TriggerProgram half = make(tuned(FeelMode::SemiAutomatic, 300, 0, 0, 0, 6), kGun, 0.5f);
    CHECK(half.armed() == TriggerArgs{TriggerWeapon{4, 6, 3}});
    // The game's Off is respected: no break is invented.
    TriggerProgram off = make(tuned(FeelMode::SemiAutomatic, 300, 0, 0, 0, 6), kOff);
    CHECK(off.output(kT0) == kOff);
}

TEST_CASE("trigger program: a per-weapon melee strength sets the held resistance, capped") {
    TriggerProgram p = make(tuned(FeelMode::Melee, 0, 0, 0, 0, 3), kMelee);
    CHECK(p.armed() == TriggerArgs{TriggerFeedback{4, 3}});
    p.on_report(true, kT0);
    CHECK(p.output(at(300)) == TriggerArgs{TriggerFeedback{4, 3}});
    TriggerProgram heavy = make(tuned(FeelMode::Melee, 0, 0, 0, 0, 8), kMelee);
    CHECK(heavy.armed() == TriggerArgs{TriggerFeedback{4, feel::kMaxHeldStrength}});
}

TEST_CASE("trigger program: the status byte is not trusted until it has caught up") {
    TriggerProgram p = make(spec(FeelMode::Automatic, 200));
    CHECK(p.trust_status(kT0));
    p.on_report(true, kT0);
    CHECK_FALSE(p.trust_status(at(1)));  // kicking
    CHECK_FALSE(p.trust_status(at(40)));  // Off between rounds
    p.on_report(false, at(60));
    // Armed again, but the pad still reports the Off it was given.
    CHECK_FALSE(p.trust_status(at(61)));
    CHECK_FALSE(p.trust_status(at(60 + feel::kStatusSettleMs - 1)));
    CHECK(p.trust_status(at(60 + feel::kStatusSettleMs + 1)));
}

TEST_CASE("trigger program: per-weapon descriptions") {
    CHECK(describe_feel(tuned(FeelMode::Automatic, 100, 4, 45, 40, 3, 4, 6)) ==
          "automatic 100 0 0 4 45 40 3 4 6");
}
