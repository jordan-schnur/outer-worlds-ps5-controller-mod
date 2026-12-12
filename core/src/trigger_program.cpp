#include "ow2ds/trigger_program.h"

#include "ow2ds/trigger_effects.h"
#include "ow2ds/trigger_feel_tuning.h"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <string>
#include <cmath>
#include <type_traits>
#include <variant>

namespace ow2ds {
namespace {

bool is_off(const TriggerArgs& a) {
    if (std::holds_alternative<TriggerOff>(a)) return true;
    // Scaled to nothing: the encoder sends these as Off too.
    if (const auto* w = std::get_if<TriggerWeapon>(&a)) return w->strength == 0;
    if (const auto* f = std::get_if<TriggerFeedback>(&a)) return f->strength == 0;
    return false;
}

// Where the click begins: kicks play from here, so they are felt where the
// finger is and never from zone 0, which buzzes at rest (res. 1.5).
std::uint8_t start_zone(const TriggerArgs& a) {
    const int z = std::visit(
        [](const auto& e) -> int {
            using T = std::decay_t<decltype(e)>;
            if constexpr (std::is_same_v<T, TriggerWeapon>) return e.start;
            else if constexpr (std::is_same_v<T, TriggerFeedback>) return e.position;
            else if constexpr (std::is_same_v<T, TriggerSlope>) return e.start_position;
            else if constexpr (std::is_same_v<T, TriggerVibration>) return e.position;
            else return feel::kMinVibrationZone;
        },
        a);
    return static_cast<std::uint8_t>(std::clamp<int>(z, feel::kMinVibrationZone, 9));
}

// Where the click lets go: the finger is past here once the game fires, so
// a charge ramp resists from here on.
std::uint8_t end_zone(const TriggerArgs& a) {
    if (const auto* w = std::get_if<TriggerWeapon>(&a)) return w->end;
    return start_zone(a);
}

std::string join(std::initializer_list<int> values) {
    std::string out;
    for (const int v : values) out += " " + std::to_string(v);
    return out;
}

template <std::size_t N>
std::string join(const std::array<std::uint8_t, N>& values) {
    std::string out;
    for (const int v : values) out += " " + std::to_string(v);
    return out;
}

}  // namespace

std::string describe_trigger(const TriggerArgs& args) {
    return std::visit(
        [](const auto& e) -> std::string {
            using T = std::decay_t<decltype(e)>;
            if constexpr (std::is_same_v<T, TriggerOff>) return "off";
            else if constexpr (std::is_same_v<T, TriggerFeedback>)
                return "feedback" + join({e.position, e.strength});
            else if constexpr (std::is_same_v<T, TriggerWeapon>)
                return "weapon" + join({e.start, e.end, e.strength});
            else if constexpr (std::is_same_v<T, TriggerVibration>)
                return "vibration" + join({e.position, e.amplitude, e.frequency});
            else if constexpr (std::is_same_v<T, TriggerSlope>)
                return "slope" + join({e.start_position, e.end_position, e.start_strength, e.end_strength});
            else if constexpr (std::is_same_v<T, TriggerMultiFeedback>)
                return "multifeedback" + join(e.strengths);
            else return "multivibration" + join({e.frequency}) + join(e.amplitudes);
        },
        args);
}

std::string describe_feel(const FeelSpec& spec) {
    static constexpr const char* kNames[] = {"semiautomatic", "automatic", "burst",
                                             "charge", "burstcharge", "melee"};
    std::string out = kNames[static_cast<int>(spec.mode)] +
                      join({spec.shot_interval_ms, spec.burst_count, spec.charge_ms});
    const bool tuned = spec.kick_amplitude || spec.kick_frequency || spec.kick_ms ||
                       spec.strength || spec.break_start || spec.break_end;
    if (tuned)
        out += join({spec.kick_amplitude, spec.kick_frequency, spec.kick_ms, spec.strength,
                     spec.break_start, spec.break_end});
    return out;
}

void TriggerProgram::settle(bool down) {
    down_ = down;
    const bool plain_melee = spec_.mode == FeelMode::Melee && spec_.strength == 0;
    if (!has_feel_ || is_off(base_) || plain_melee) {
        phase_ = Phase::Idle;
        return;
    }
    // A change under a finger the game already sees as down must not start a
    // kick or a ramp in the middle of a pull: wait slack for the release.
    phase_ = down ? Phase::Waiting : Phase::Armed;
}

void TriggerProgram::set_base(const TriggerArgs& base, bool down) {
    if (base == base_) return;
    base_ = base;
    settle(down);
}

void TriggerProgram::set_feel(const FeelSpec& spec, float scale, bool down) {
    if (has_feel_ && spec == spec_ && scale == scale_) return;
    spec_ = spec;
    scale_ = std::isfinite(scale) ? std::clamp(scale, 0.0f, 1.0f) : 0.0f;
    has_feel_ = true;
    settle(down);
}

void TriggerProgram::clear_feel() {
    has_feel_ = false;
    phase_ = Phase::Idle;
}

void TriggerProgram::reset_hold() {
    down_ = false;
    if (phase_ != Phase::Idle) phase_ = Phase::Armed;
}

void TriggerProgram::on_report(bool down, double now) {
    if (down == down_) return;
    down_ = down;
    switch (phase_) {
    case Phase::Idle:
        break;
    case Phase::Armed:
    case Phase::Released:
        if (down) {
            phase_ = Phase::Firing;
            since_ = now;
            ++presses_;
            pressed_at_ = now;
        }
        break;
    case Phase::Firing:
        if (down) break;
        ++releases_;
        released_at_ = now;
        if (spec_.mode == FeelMode::Charge || spec_.mode == FeelMode::BurstCharge) {
            phase_ = Phase::Released;
            since_ = now;
        } else {
            phase_ = Phase::Armed;
        }
        break;
    case Phase::Waiting:
        if (!down) phase_ = Phase::Armed;
        break;
    }
}

int TriggerProgram::interval_ms() const {
    if (spec_.shot_interval_ms > 0) return spec_.shot_interval_ms;
    const bool burst = spec_.mode == FeelMode::Burst || spec_.mode == FeelMode::BurstCharge;
    return burst ? feel::kDefaultBurstIntervalMs : feel::kDefaultAutoIntervalMs;
}

int TriggerProgram::burst_count() const {
    return spec_.burst_count > 0 ? spec_.burst_count : feel::kDefaultBurstCount;
}

int TriggerProgram::charge_ms() const {
    return spec_.charge_ms > 0 ? spec_.charge_ms : feel::kDefaultChargeMs;
}

std::uint8_t TriggerProgram::kick_amplitude() const {
    return spec_.kick_amplitude > 0 ? spec_.kick_amplitude : feel::kKickAmplitude;
}

std::uint8_t TriggerProgram::kick_frequency() const {
    return spec_.kick_frequency > 0 ? spec_.kick_frequency : feel::kKickFrequency;
}

int TriggerProgram::kick_ms(int interval) const {
    const int wanted = spec_.kick_ms > 0 ? spec_.kick_ms : feel::kKickMs;
    // Leave two writes of Off before the next round, so one late write cannot
    // merge two kicks, but never so short that no write lands inside the kick.
    return std::max(feel::kMinKickMs, std::min(wanted, interval - feel::kMinKickMs));
}

bool TriggerProgram::trust_status(double now) {
    // The settle time runs from the first report that sees the click back,
    // which is within a report interval of when it went back on.
    const bool matches = status_matches(now);
    if (!matches || mismatched_) mismatch_at_ = now;
    mismatched_ = !matches;
    return matches && (now - mismatch_at_) * 1000.0 >= feel::kStatusSettleMs;
}

TriggerArgs TriggerProgram::vibration(std::uint8_t position, std::uint8_t amplitude,
                                      std::uint8_t frequency) const {
    const TriggerArgs capped =
        TriggerVibration{position, std::min(amplitude, feel::kMaxAmplitude), frequency};
    return scale_trigger(capped, scale_);
}

TriggerArgs TriggerProgram::kicks(double t_ms, int interval, int count, std::uint8_t position) const {
    if (t_ms < 0.0 || interval <= 0) return TriggerOff{};
    const double round = std::floor(t_ms / interval);
    if (count >= 0 && round >= count) return TriggerOff{};
    // Too close to render as separate pulses through the write rate: one
    // buzz for as long as the rounds last.
    const int amp = kick_amplitude();
    const int kick = kick_ms(interval);
    if (interval < feel::kMinPulseIntervalMs || interval < kick + feel::kWriteIntervalMs ||
        (spec_.mode == FeelMode::Automatic && interval < feel::kAutoPulseMinIntervalMs)) {
        // The buzz keeps the weapon's weight relative to the default kick.
        const long buzz = std::lround(static_cast<double>(amp) * feel::kBuzzAmplitude / feel::kKickAmplitude);
        return vibration(position, static_cast<std::uint8_t>(std::clamp<long>(buzz, 1, feel::kMaxAmplitude)),
                         feel::kBuzzFrequency);
    }
    if (t_ms - round * interval < kick)
        return vibration(position, static_cast<std::uint8_t>(amp), kick_frequency());
    return TriggerOff{};
}

TriggerArgs TriggerProgram::armed() const {
    if (phase_ == Phase::Idle) return base_;
    if (spec_.strength > 0) {
        if (const auto* w = std::get_if<TriggerWeapon>(&base_)) {
            const int start = std::clamp<int>(spec_.break_start > 0 ? spec_.break_start : w->start, 2, 7);
            const int end = std::clamp<int>(spec_.break_end > 0 ? spec_.break_end : w->end, start + 1, 8);
            return scale_trigger(TriggerWeapon{static_cast<std::uint8_t>(start), static_cast<std::uint8_t>(end),
                                               std::min<std::uint8_t>(spec_.strength, 8)},
                                 scale_);
        }
        if (const auto* f = std::get_if<TriggerFeedback>(&base_)) {
            // A held resistance tires the finger: the same cap as the charge ramp.
            return scale_trigger(TriggerFeedback{f->position, std::min(spec_.strength, feel::kMaxHeldStrength)},
                                 scale_);
        }
        return base_;
    }
    if (spec_.mode == FeelMode::Automatic) {
        if (const auto* w = std::get_if<TriggerWeapon>(&base_)) {
            TriggerWeapon light = *w;
            const long s = std::lround(w->strength * feel::kAutoBreakFactor);
            light.strength = static_cast<std::uint8_t>(std::clamp<long>(s, 1, 8));
            return light;
        }
    }
    return base_;
}

TriggerArgs TriggerProgram::firing(double t_ms) const {
    const TriggerArgs click = armed();
    switch (spec_.mode) {
    case FeelMode::SemiAutomatic:
        if constexpr (feel::kSemiKickMs > 0) {
            if (t_ms < feel::kSemiKickMs)
                return vibration(start_zone(click), feel::kKickAmplitude, feel::kKickFrequency);
            return TriggerOff{};
        }
        // The click's own snap is the slack: nothing to add, nothing to send.
        return click;
    case FeelMode::Automatic:
        return kicks(t_ms, interval_ms(), -1, start_zone(click));
    case FeelMode::Burst:
        return kicks(t_ms, interval_ms(), burst_count(), start_zone(click));
    case FeelMode::Charge:
    case FeelMode::BurstCharge: {
        const int full = charge_ms();
        const bool timed = spec_.charge_ms > 0;
        const std::uint8_t at = end_zone(click);
        if (timed && t_ms >= full && t_ms < full + feel::kChargeCueMs)
            return vibration(at, feel::kChargeCueAmplitude, feel::kChargeCueFrequency);
        const int top = std::min(feel::kChargeMaxStrength, feel::kMaxHeldStrength);
        const double share = std::clamp(t_ms / full, 0.0, 1.0);
        const int s = 1 + static_cast<int>(std::floor((top - 1) * share));
        return scale_trigger(TriggerFeedback{at, static_cast<std::uint8_t>(s)}, scale_);
    }
    case FeelMode::Melee:
        break;
    }
    return click;
}

TriggerArgs TriggerProgram::released(double t_ms) const {
    if (spec_.mode == FeelMode::BurstCharge) {
        const int interval = interval_ms();
        const int count = burst_count();
        if (t_ms < static_cast<double>(interval) * count)
            return kicks(t_ms, interval, count, feel::kMinVibrationZone);
        return armed();
    }
    if (t_ms < feel::kReleaseCueMs)
        return vibration(feel::kMinVibrationZone, feel::kReleaseCueAmplitude, feel::kReleaseCueFrequency);
    return armed();
}

TriggerArgs TriggerProgram::output(double now) const {
    // The microsecond keeps a round due exactly now from landing a hair early
    // through floating-point subtraction.
    const double t_ms = (now - since_) * 1000.0 + 1e-3;
    switch (phase_) {
    case Phase::Idle:
        return base_;
    case Phase::Armed:
        return armed();
    case Phase::Waiting:
        return TriggerOff{};
    case Phase::Firing:
        if (t_ms >= feel::kMaxActiveMs) {
            const TriggerArgs click = armed();
            // A semi-automatic adds nothing, so there is nothing to stop.
            const TriggerArgs held = firing(0.0);
            return held == click ? click : TriggerArgs{TriggerOff{}};
        }
        return firing(t_ms);
    case Phase::Released:
        return released(t_ms);
    }
    return base_;
}

}  // namespace ow2ds
