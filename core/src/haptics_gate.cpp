#include "ow2ds/haptics_gate.h"

#include <algorithm>
#include <cmath>

namespace ow2ds {
namespace {

// One-pole smoothing coefficient for a time constant; 0 s is instant.
double coef(double seconds, double rate) {
    if (!(seconds > 0.0)) return 0.0;
    return std::exp(-1.0 / (seconds * rate));
}

double follow(double env, double x, double att, double rel) {
    const double a = x > env ? att : rel;
    return a * env + (1.0 - a) * x;
}

double db_to_gain(double db) { return std::pow(10.0, db / 20.0); }

}  // namespace

OnsetGate::OnsetGate(double rate, const HapticsTuning& t)
    : enabled_(t.gate),
      fast_att_(coef(t.fast_attack_ms / 1000.0, rate)),
      fast_rel_(coef(t.fast_release_ms / 1000.0, rate)),
      slow_att_(coef(t.slow_attack_ms / 1000.0, rate)),
      slow_rel_(coef(t.slow_release_ms / 1000.0, rate)),
      peak_decay_(coef(t.peak_window_s, rate)),
      gain_att_(coef(t.gate_attack_ms / 1000.0, rate)),
      gain_rel_(coef(t.gate_release_ms / 1000.0, rate)),
      open_level_(db_to_gain(t.gate_open_dbfs)),
      relative_(db_to_gain(t.gate_relative_db)),
      hysteresis_(db_to_gain(-std::fabs(t.gate_hysteresis_db))),
      hold_samples_(static_cast<int>(t.gate_hold_ms / 1000.0 * rate)),
      onset_range_(t.onset_range > 0.0f ? t.onset_range : 1.0),
      sustain_(std::clamp(t.sustain, 0.0f, 1.0f)),
      beat_enabled_(t.beat_lock),
      rate_(rate),
      beat_min_(t.beat_min_interval_s),
      beat_max_(t.beat_max_interval_s),
      beat_tolerance_(t.beat_tolerance),
      beat_keep_(1.0 - std::clamp(t.beat_suppression, 0.0f, 1.0f)),
      beat_count_(std::max(2, t.beat_count)) {}

void OnsetGate::note_onset() {
    if (last_onset_ >= 0) {
        const double interval = static_cast<double>(now_ - last_onset_) / rate_;
        if (!intervals_.empty()) {
            const double expected = intervals_.back();
            if (std::fabs(interval - expected) > beat_tolerance_ * expected) {
                if (beat_locked_) {
                    // Off the grid while a beat plays: a game event on top of
                    // the music. It passes for a moment, and the grid is kept
                    // (measured from the last onset on it), so the beat does
                    // not leak back in while the lock rebuilds. OURS: the
                    // pass lasts half a beat, at most 200 ms.
                    bypass_until_ = now_ + static_cast<std::int64_t>(std::min(0.2, 0.5 * expected) * rate_);
                    return;
                }
                intervals_.clear();
            }
        }
        if (interval >= beat_min_ && interval <= beat_max_) {
            intervals_.push_back(interval);
            if (intervals_.size() > static_cast<std::size_t>(beat_count_)) {
                intervals_.erase(intervals_.begin());
            }
        } else {
            intervals_.clear();
        }
    }
    last_onset_ = now_;
    beat_locked_ = beat_enabled_ && intervals_.size() >= static_cast<std::size_t>(beat_count_);
}

StereoFrame OnsetGate::process(StereoFrame in) {
    if (!enabled_) return in;
    const double x = std::max(std::fabs(in.left), std::fabs(in.right));
    fast_ = follow(fast_, std::isfinite(x) ? x : 0.0, fast_att_, fast_rel_);
    // The slow envelope follows the fast one rather than the raw signal, so
    // for steady content the two settle on the same level and their ratio
    // sits near 1 instead of riding every waveform peak.
    slow_ = follow(slow_, fast_, slow_att_, slow_rel_);
    peak_ = std::max(fast_, peak_ * peak_decay_);

    const double threshold = std::max(open_level_, peak_ * relative_);
    if (fast_ > threshold) {
        open_ = true;
        close_countdown_ = hold_samples_;
    } else if (open_ && fast_ < threshold * hysteresis_) {
        if (close_countdown_ > 0) --close_countdown_;
        else open_ = false;
    }

    const double ratio = fast_ / std::max(slow_, 1e-9);
    const double onset = open_ ? std::clamp((ratio - 1.0) / onset_range_, 0.0, 1.0) : 0.0;
    // An onset event: the onset gain crossing a half, re-armed once it has
    // fallen back, so one hit counts once.
    if (armed_ && onset > 0.5) {
        armed_ = false;
        note_onset();
    } else if (!armed_ && onset < 0.2) {
        armed_ = true;
    }
    // A beat that stops (a gap of two beats) no longer counts as one.
    if (beat_locked_ && !intervals_.empty() &&
        static_cast<double>(now_ - last_onset_) / rate_ > 2.0 * intervals_.back()) {
        beat_locked_ = false;
        intervals_.clear();
    }
    ++now_;

    double target = 0.0;
    if (open_) {
        target = std::max(onset, sustain_);
        if (beat_locked_ && now_ >= bypass_until_) target *= beat_keep_;
    }
    // Hold the gain at its recent high before letting it fall, so a hit is
    // felt whole rather than cut as soon as the slow envelope catches up.
    if (target >= held_) {
        held_ = target;
        held_countdown_ = hold_samples_;
    } else if (held_countdown_ > 0) {
        --held_countdown_;
    } else {
        held_ = target;
    }
    gain_ = held_ > gain_ ? gain_att_ * gain_ + (1.0 - gain_att_) * held_
                          : gain_rel_ * gain_ + (1.0 - gain_rel_) * held_;
    if (gain_ < 1e-6) gain_ = 0.0;  // no denormals in long silences
    const float g = static_cast<float>(gain_);
    return {in.left * g, in.right * g};
}

void OnsetGate::process(std::span<StereoFrame> frames) {
    for (StereoFrame& f : frames) f = process(f);
}

FatigueLimiter::FatigueLimiter(double rate, const HapticsTuning& t, double full_scale)
    : power_coef_(coef(t.fatigue_window_s, rate)),
      att_(coef(t.fatigue_attack_s, rate)),
      rel_(coef(t.fatigue_release_s, rate)),
      threshold_sq_(static_cast<double>(t.fatigue_threshold) * t.fatigue_threshold * full_scale *
                    full_scale),
      reduced_(db_to_gain(-std::fabs(t.fatigue_db))) {}

StereoFrame FatigueLimiter::process(StereoFrame in) {
    const double x = std::max(std::fabs(in.left), std::fabs(in.right));
    power_ = power_coef_ * power_ + (1.0 - power_coef_) * x * x;
    const double target = power_ > threshold_sq_ ? reduced_ : 1.0;
    gain_ = target < gain_ ? att_ * gain_ + (1.0 - att_) * target
                           : rel_ * gain_ + (1.0 - rel_) * target;
    const float g = static_cast<float>(gain_);
    return {in.left * g, in.right * g};
}

Ducker::Ducker(double rate, const HapticsTuning& t)
    : att_(coef(t.duck_attack_ms / 1000.0, rate)),
      rel_(coef(t.duck_release_ms / 1000.0, rate)),
      ducked_(db_to_gain(-std::fabs(t.duck_db))) {}

StereoFrame Ducker::process(StereoFrame in, bool rumble_active, double floor_gain) {
    const double target = std::min(rumble_active ? ducked_ : 1.0, floor_gain);
    gain_ = target < gain_ ? att_ * gain_ + (1.0 - att_) * target
                           : rel_ * gain_ + (1.0 - rel_) * target;
    const float g = static_cast<float>(gain_);
    return {in.left * g, in.right * g};
}

AudioPathMixer::AudioPathMixer(double rate, const HapticsTuning& t, float gain, float rumble_mix)
    : enabled_(t.gate),
      ceiling_(std::clamp(t.ceiling, 0.05f, 1.0f)),
      gain_(gain),
      rumble_mix_(rumble_mix),
      fade_step_(t.pause_fade_ms > 0.0f ? 1.0 / (t.pause_fade_ms / 1000.0 * rate) : 1.0),
      fatigue_(rate, t, std::clamp(t.ceiling, 0.05f, 1.0f)),
      ducker_(rate, t) {}

StereoFrame AudioPathMixer::process(StereoFrame audio, StereoFrame rumble, bool rumble_active,
                                    double duck_gain) {
    StereoFrame a{audio.left * gain_, audio.right * gain_};
    if (enabled_) {
        a = {ceiling_ * soft_limit(a.left / ceiling_), ceiling_ * soft_limit(a.right / ceiling_)};
        a = fatigue_.process(a);
        a = ducker_.process(a, rumble_active, duck_gain);
    }
    // A linear fade: the pause takes effect over pause_fade_ms, no click.
    fade_ = paused_ ? std::max(0.0, fade_ - fade_step_) : std::min(1.0, fade_ + fade_step_);
    const float f = static_cast<float>(fade_);
    return mix_haptics({a.left * f, a.right * f}, rumble, rumble_mix_);
}

namespace {
// Butterworth sections: one at Q 0.7071 for 2nd order, two at these Qs for
// 4th order, so the cutoff stays the -3 dB point.
constexpr double kQ4a = 0.5411961001461970;
constexpr double kQ4b = 1.3065629648763766;
}  // namespace

AudioHapticsProcessor::AudioHapticsProcessor(double input_rate, float lowpass_hz,
                                             const HapticsTuning& t)
    : use_highpass_(t.highpass_hz > 0.0f),
      dc_left_(input_rate),
      dc_right_(input_rate),
      hp_left_(Biquad::highpass(t.highpass_hz > 0.0f ? t.highpass_hz : 1.0f, input_rate)),
      hp_right_(Biquad::highpass(t.highpass_hz > 0.0f ? t.highpass_hz : 1.0f, input_rate)),
      fourth_order_(t.lowpass_order >= 4),
      lp1_left_(Biquad::lowpass(lowpass_hz, input_rate, t.lowpass_order >= 4 ? kQ4a : 0.7071067811865476)),
      lp1_right_(Biquad::lowpass(lowpass_hz, input_rate, t.lowpass_order >= 4 ? kQ4a : 0.7071067811865476)),
      lp2_left_(Biquad::lowpass(lowpass_hz, input_rate, kQ4b)),
      lp2_right_(Biquad::lowpass(lowpass_hz, input_rate, kQ4b)),
      decimator_(haptics_decimation_factor(input_rate)),
      output_rate_(input_rate / haptics_decimation_factor(input_rate)),
      gate_(input_rate / haptics_decimation_factor(input_rate), t) {}

StereoFrame AudioHapticsProcessor::filter(StereoFrame f) {
    float l = std::isfinite(f.left) ? f.left : 0.0f;
    float r = std::isfinite(f.right) ? f.right : 0.0f;
    if (use_highpass_) {
        l = hp_left_.process(l);
        r = hp_right_.process(r);
    } else {
        l = dc_left_.process(l);
        r = dc_right_.process(r);
    }
    l = lp1_left_.process(l);
    r = lp1_right_.process(r);
    if (fourth_order_) {
        l = lp2_left_.process(l);
        r = lp2_right_.process(r);
    }
    return {l, r};
}

void AudioHapticsProcessor::process(std::span<const StereoFrame> in,
                                    std::vector<StereoFrame>& out) {
    scratch_.clear();
    scratch_.reserve(in.size());
    for (const StereoFrame& f : in) scratch_.push_back(filter(f));
    const std::size_t first = out.size();
    decimator_.process(scratch_, out);
    for (std::size_t i = first; i < out.size(); ++i) {
        const float raw = std::max(std::fabs(out[i].left), std::fabs(out[i].right));
        out[i] = gate_.process(out[i]);
        const float gated = std::max(std::fabs(out[i].left), std::fabs(out[i].right));
        stats_.raw_peak = std::max(stats_.raw_peak, raw);
        stats_.gated_peak = std::max(stats_.gated_peak, gated);
        stats_.open_frames += gate_.open() ? 1 : 0;
        ++stats_.frames;
    }
}

HapticsGateStats AudioHapticsProcessor::take_stats() {
    const HapticsGateStats s = stats_;
    stats_ = HapticsGateStats{};
    return s;
}

}  // namespace ow2ds
