#pragma once

#include "ow2ds/trigger_args.h"

#include <cstdint>
#include <string>

namespace ow2ds {

// How the equipped weapon fires (the `triggerfeel` pipe line): a firing shape
// and its timing, and optionally the per-weapon numbers a feel table computed
// from the weapon's stats. Nothing here is specific to one game. 0 for any
// number means not known or not given; the program then uses its default.
enum class FeelMode : std::uint8_t { SemiAutomatic, Automatic, Burst, Charge, BurstCharge, Melee };

struct FeelSpec {
    FeelMode mode = FeelMode::SemiAutomatic;
    std::uint16_t shot_interval_ms = 0;
    std::uint8_t burst_count = 0;
    std::uint16_t charge_ms = 0;
    // Per-weapon kick: amplitude 1-8 (capped), frequency, length in ms.
    std::uint8_t kick_amplitude = 0;
    std::uint8_t kick_frequency = 0;
    std::uint8_t kick_ms = 0;
    // Per-weapon click while armed: the strength of a Weapon base's break (or
    // a Feedback base's held resistance, capped), and the break's zones.
    // Applied only over a base the game gave; an Off base stays Off.
    std::uint8_t strength = 0;
    std::uint8_t break_start = 0;
    std::uint8_t break_end = 0;

    bool operator==(const FeelSpec&) const = default;
};

// An effect and a firing description as their pipe lines would spell them,
// after the side: "weapon 4 6 2", "automatic 100 0 0".
std::string describe_trigger(const TriggerArgs& args);
std::string describe_feel(const FeelSpec& spec);

// One trigger's dynamic behaviour: from the game's base effect, the weapon's
// firing description, the press the game is shown and the clock, which
// effect should be on the trigger now. docs/trigger-feel.md is the design.
//
// Pure: no I/O, time is passed in as seconds on a monotonic clock. output()
// depends only on the recorded phase, its timestamps and `now`, so a kick
// ends on time whether or not another input report arrives.
class TriggerProgram {
public:
    enum class Phase : std::uint8_t { Idle, Armed, Firing, Released, Waiting };

    // The game's effect for this trigger, already scaled by the strength
    // scale; `down` is whether the game is shown the trigger pressed now.
    void set_base(const TriggerArgs& base, bool down);
    // The weapon's firing description, or none (`triggerfeel <side> off`).
    // `scale` is the trigger strength scale applied to what the program adds.
    void set_feel(const FeelSpec& spec, float scale, bool down);
    void clear_feel();
    // Called with each input report: whether the game is shown the trigger
    // pressed. Edges move the phase; repeats change nothing.
    void on_report(bool down, double now);
    // A new connection: the hold state is gone, the pad starts released.
    void reset_hold();

    // The effect to put on the trigger at `now`.
    TriggerArgs output(double now) const;
    // The effect the actuation judges presses by (the click as armed).
    TriggerArgs armed() const;
    // True when the pad's status byte describes the armed effect at `now`,
    // so the actuation may trust it; false while a kick, a cue or Off is on
    // the trigger instead.
    bool status_matches(double now) const { return output(now) == armed(); }
    // status_matches, held false until the armed click has been back on the
    // trigger for kStatusSettleMs, so a stale byte from a kick is not read.
    bool trust_status(double now);

    bool active() const noexcept { return phase_ != Phase::Idle; }
    // Edges into Firing (a press while armed) and out of it (the release),
    // counted, with the time of the latest of each: the shot kick
    // (shot_kick.h) reads them once per worker tick, so an edge between two
    // ticks is not lost.
    std::uint32_t presses() const noexcept { return presses_; }
    std::uint32_t releases() const noexcept { return releases_; }
    double pressed_at() const noexcept { return pressed_at_; }
    double released_at() const noexcept { return released_at_; }
    const FeelSpec& feel() const noexcept { return spec_; }
    bool has_feel() const noexcept { return has_feel_; }
    Phase phase() const noexcept { return phase_; }
    const TriggerArgs& base() const noexcept { return base_; }

private:
    void settle(bool down);
    TriggerArgs firing(double t_ms) const;
    TriggerArgs released(double t_ms) const;
    // Kicks of `count` rounds (count < 0: unbounded) every `interval_ms`
    // from t = 0, at zone `position`; Off between them.
    TriggerArgs kicks(double t_ms, int interval_ms, int count, std::uint8_t position) const;
    TriggerArgs vibration(std::uint8_t position, std::uint8_t amplitude, std::uint8_t frequency) const;
    int interval_ms() const;
    int burst_count() const;
    int charge_ms() const;
    std::uint8_t kick_amplitude() const;
    std::uint8_t kick_frequency() const;
    int kick_ms(int interval) const;

    TriggerArgs base_ = TriggerOff{};
    FeelSpec spec_;
    bool has_feel_ = false;
    double mismatch_at_ = -1e9;
    bool mismatched_ = false;
    float scale_ = 1.0f;
    Phase phase_ = Phase::Idle;
    bool down_ = false;
    double since_ = 0.0;  // when Firing or Released began
    std::uint32_t presses_ = 0;
    std::uint32_t releases_ = 0;
    double pressed_at_ = 0.0;
    double released_at_ = 0.0;
};

}  // namespace ow2ds
