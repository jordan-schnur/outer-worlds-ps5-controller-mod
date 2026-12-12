#pragma once

#include "ow2ds/trigger_args.h"

#include <cstdint>
#include <string>

namespace ow2ds {

// How the equipped weapon fires, as the Lua mod reads it from the game's
// fire mode (the `triggerfeel` pipe line). 0 for a time or count means not
// known; the program then uses its per-mode default.
enum class FeelMode : std::uint8_t { SemiAutomatic, Automatic, Burst, Charge, BurstCharge, Melee };

struct FeelSpec {
    FeelMode mode = FeelMode::SemiAutomatic;
    std::uint16_t shot_interval_ms = 0;
    std::uint8_t burst_count = 0;
    std::uint16_t charge_ms = 0;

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

    bool active() const noexcept { return phase_ != Phase::Idle; }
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

    TriggerArgs base_ = TriggerOff{};
    FeelSpec spec_;
    bool has_feel_ = false;
    float scale_ = 1.0f;
    Phase phase_ = Phase::Idle;
    bool down_ = false;
    double since_ = 0.0;  // when Firing or Released began
};

}  // namespace ow2ds
