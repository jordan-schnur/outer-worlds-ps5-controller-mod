#include "ow2ds/game_mix.h"

#include "ow2ds/protocol.h"

#include <algorithm>
#include <cmath>

namespace ow2ds {
namespace {

// Ours: the game's rumble goes down as fast as the shot's sound does (the
// ducker's 5 ms) and comes back as slowly (150 ms), so neither clicks.
constexpr double kRumbleAttackS = 0.005;
constexpr double kRumbleReleaseS = 0.150;

double one_pole(double seconds, double rate) { return std::exp(-1.0 / (seconds * rate)); }

constexpr float kMinRingMs = 16.0f;
constexpr float kMaxRingMs = 64.0f;

}  // namespace

double shot_duck_gain(float db) {
    if (!(db > 0.0f)) return 1.0;
    if (db >= kShotDuckSilentDb) return 0.0;
    return std::pow(10.0, -static_cast<double>(db) / 20.0);
}

GameMix::GameMix(double rate, const Config& c)
    : rate_(rate),
      synth_(rate, c.haptics_rumble_low_hz, c.haptics_rumble_high_hz),
      mixer_(rate, c.haptics, c.haptics_gain, c.haptics_rumble_mix),
      tick_(rate, c.haptics_ui_ticks),
      rumble_attack_(one_pole(kRumbleAttackS, rate)),
      rumble_release_(one_pole(kRumbleReleaseS, rate)) {}

void GameMix::mix(std::span<const StereoFrame> audio, std::span<StereoFrame> out, double now,
                  const GameMixInputs& in) {
    synth_.set(in.rumble);
    const bool rumble_active = in.rumble.low != 0 || in.rumble.high != 0;
    mixer_.set_gain(in.gain);
    mixer_.set_paused(in.paused);
    const bool kicks_allowed = in.ticks_allowed && !in.paused;
    const ShotTrain& train = shot_.train();
    const double sound_duck = shot_duck_gain(train.duck_db);
    const double rumble_duck = shot_duck_gain(train.rumble_duck_db);
    const std::size_t n = std::min(audio.size(), out.size());
    // Never stale frames to the pad if a caller gets the sizes wrong.
    for (std::size_t i = n; i < out.size(); ++i) out[i] = StereoFrame{};
    for (std::size_t i = 0; i < n; ++i) {
        const double t = now + static_cast<double>(i) / rate_;
        // The kick goes in with the game's rumble: synthesized, on top of the
        // sound, not under the pause fade (a press only starts a train when
        // nothing is paused), and it ducks the sound so the same shot's
        // sound is not felt again a little later. Pause and the switches
        // stop a kick at once, not at the worker's next tick.
        const float k = kicks_allowed ? shot_.sample(t) : 0.0f;
        const bool window = shot_.duck(t);
        const double target = window ? rumble_duck : 1.0;
        rumble_gain_ = target < rumble_gain_
                           ? rumble_attack_ * rumble_gain_ + (1.0 - rumble_attack_) * target
                           : rumble_release_ * rumble_gain_ + (1.0 - rumble_release_) * target;
        // Settles exactly, so the game's rumble is untouched outside a window.
        if (std::fabs(rumble_gain_ - target) < 1e-6) rumble_gain_ = target;
        StereoFrame r = synth_.next();
        if (rumble_gain_ != 1.0) {
            const float g = static_cast<float>(rumble_gain_);
            r = {r.left * g, r.right * g};
        }
        r = {r.left + k, r.right + k};
        StereoFrame f = mixer_.process(audio[i], r, rumble_active, window ? sound_duck : 1.0);
        // The tick is added after the mixer, so the pause fade (the Lua
        // mod's haptics pause, in menus and cutscenes) does not reach it;
        // the effects switch, the game's own vibration setting and
        // XInputEnable still do.
        const float tick = tick_.next();
        if (tick != 0.0f && in.ticks_allowed)
            f = {soft_limit(f.left + tick), soft_limit(f.right + tick)};
        out[i] = in.muted ? StereoFrame{} : f;
    }
}

RingTarget ring_target(float ms, double rate) {
    const double clamped = std::clamp(std::isfinite(ms) ? ms : 32.0f, kMinRingMs, kMaxRingMs);
    const std::size_t report = kHapticsSamplesPerReport / 2;
    RingTarget t;
    t.keep = static_cast<std::size_t>(std::lround(clamped / 1000.0 * rate));
    t.max_backlog = 2 * t.keep;
    // Two thirds of the target, as before, and never less than one report,
    // or every read after priming would run dry again.
    t.prime = std::max(report, t.keep * 2 / 3);
    return t;
}

void ShotRehearsal::schedule(const ShotPlayer& p, double now, std::size_t frames, double rate) {
    const ShotTrain& train = p.train();
    for (std::size_t i = 0; i < frames; ++i) {
        const double t = now + static_cast<double>(i) / rate;
        const int k = kick_index_at(train, t - p.shift());
        if (k < 0 || (train.id == last_id_ && k == last_index_)) continue;
        last_id_ = train.id;
        last_index_ = k;
        starts_[kicks_ % kKept] = train.start + p.shift() + k * train.interval_ms / 1000.0;
        ++kicks_;
    }
}

float ShotRehearsal::audio_at(double t) const {
    // A one-kick train is the thump's shape: a fast attack, a decay, a taper.
    ShotTrain thump;
    thump.count = 1;
    thump.hz = t_.audio_hz;
    thump.amplitude = t_.audio_level;
    thump.length_ms = t_.audio_ms;
    float sum = 0.0f;
    const auto kept = static_cast<std::size_t>(std::min<std::uint64_t>(kicks_, kKept));
    for (std::size_t i = 0; i < kept; ++i) {
        thump.start = starts_[i] + t_.audio_delay_ms / 1000.0;
        sum += shot_kick_sample(thump, t);
    }
    return sum;
}

Rumble ShotRehearsal::rumble_at(double t) const {
    if (!(t_.rumble_level > 0.0f)) return {0, 0};
    const auto kept = static_cast<std::size_t>(std::min<std::uint64_t>(kicks_, kKept));
    for (std::size_t i = 0; i < kept; ++i) {
        const double from = starts_[i] + t_.rumble_delay_ms / 1000.0;
        if (t >= from && t < from + t_.rumble_ms / 1000.0) {
            const auto level = static_cast<std::uint8_t>(
                std::lround(std::clamp(t_.rumble_level, 0.0f, 1.0f) * 255.0f));
            return {level, level};
        }
    }
    return {0, 0};
}

}  // namespace ow2ds
