#pragma once

#include "ow2ds/haptics_dsp.h"
#include "ow2ds/haptics_tuning.h"

#include <cstdint>
#include <span>
#include <vector>

namespace ow2ds {

// The research's case against mirroring a game mix into the actuators
// (docs/research/haptics.md, sections 0 and 3.2) is answered by these
// stages, run on the 3 kHz haptic signal. All are causal, per-sample and so
// independent of block size, and every gain they apply is smoothed.

// Passes onsets, holds steady content down. A fast envelope (follows hits)
// is compared with a slow one (follows the bed): energy that rises well
// above its own recent average opens the gain, steady music, ambience and
// speech fall to the `sustain` floor. Under the level gate (absolute floor
// and a floor relative to the recent peak, with hysteresis and hold) the
// gain is zero. Research 6.2 [5]-[7].
class OnsetGate {
public:
    OnsetGate(double rate, const HapticsTuning& t);
    StereoFrame process(StereoFrame in);
    void process(std::span<StereoFrame> frames);  // in place
    bool open() const { return open_; }
    float gain() const { return static_cast<float>(gain_); }
    bool beat_locked() const { return beat_locked_; }

private:
    void note_onset();

    bool enabled_;
    double fast_att_, fast_rel_, slow_att_, slow_rel_, peak_decay_;
    double gain_att_, gain_rel_;
    double open_level_, relative_, hysteresis_;
    int hold_samples_;
    double onset_range_, sustain_;
    double fast_ = 0, slow_ = 0, peak_ = 0;
    bool open_ = false;
    int close_countdown_ = 0;
    double held_ = 0;
    int held_countdown_ = 0;
    double gain_ = 0;

    // Beat lock.
    bool beat_enabled_;
    double rate_;
    double beat_min_, beat_max_, beat_tolerance_, beat_keep_;
    int beat_count_;
    std::int64_t now_ = 0;  // samples since start
    bool armed_ = true;
    std::int64_t last_onset_ = -1;
    std::vector<double> intervals_;
    bool beat_locked_ = false;
    std::int64_t bypass_until_ = 0;  // an off-grid onset passes until then
};

// Pulls the audio path down after a long strong stretch, so sustained combat
// does not turn into a constant buzz; recovers in quiet. Research 6.2 [10].
class FatigueLimiter {
public:
    // `full_scale` is what fatigue_threshold is a share of: the audio path's
    // ceiling, so the threshold means the same whatever the ceiling.
    FatigueLimiter(double rate, const HapticsTuning& t, double full_scale = 1.0);
    StereoFrame process(StereoFrame in);
    float gain() const { return static_cast<float>(gain_); }

private:
    double power_coef_, att_, rel_, threshold_sq_, reduced_;
    double power_ = 0, gain_ = 1;
};

// Lowers the audio path while the game's own rumble plays, so authored
// rumble reads clearly. Research 6.1 R5.
class Ducker {
public:
    Ducker(double rate, const HapticsTuning& t);
    // `floor_gain`: a second, deeper target the caller may ask for (the
    // shot's duck); the lower of the two wins, so the two never stack.
    StereoFrame process(StereoFrame in, bool rumble_active, double floor_gain = 1.0);
    float gain() const { return static_cast<float>(gain_); }

private:
    double att_, rel_, ducked_;
    double gain_ = 1;
};

// The sender-side half: strength, ceiling, fatigue, pause fade and ducking
// on the audio path, then the sum with synthesized rumble, limited.
class AudioPathMixer {
public:
    AudioPathMixer(double rate, const HapticsTuning& t, float gain, float rumble_mix);
    void set_gain(float gain) { gain_ = gain; }
    void set_paused(bool paused) { paused_ = paused; }
    // `duck_gain`: Ducker's second target, 1 for none.
    StereoFrame process(StereoFrame audio, StereoFrame rumble, bool rumble_active,
                        double duck_gain = 1.0);
    float fatigue_gain() const { return fatigue_.gain(); }

private:
    bool enabled_;
    float ceiling_;
    float gain_;
    float rumble_mix_;
    bool paused_ = false;
    double fade_step_;
    double fade_ = 1;
    FatigueLimiter fatigue_;
    Ducker ducker_;
};

// What the processor's gate did since the last take_stats(), for the log
// and `ow2ds_tool haptics-capture`.
struct HapticsGateStats {
    float raw_peak = 0.0f;    // before the gate
    float gated_peak = 0.0f;  // after it
    std::uint64_t open_frames = 0;
    std::uint64_t frames = 0;
};

// Captured game audio to the haptic signal at kHapticsRate: high-pass (or
// the DC blocker alone), low-pass of order 2 or 4, decimate, then the onset
// gate. Strength and everything after it belong to AudioPathMixer, so the
// gate's thresholds see the signal as captured.
class AudioHapticsProcessor {
public:
    AudioHapticsProcessor(double input_rate, float lowpass_hz, const HapticsTuning& tuning);
    // Appends the output frames to `out`. A non-finite input sample counts
    // as silence, so one bad sample from a driver cannot leave the filters'
    // state NaN for good.
    void process(std::span<const StereoFrame> in, std::vector<StereoFrame>& out);
    double output_rate() const { return output_rate_; }
    HapticsGateStats take_stats();

private:
    StereoFrame filter(StereoFrame f);

    bool use_highpass_;
    DcBlocker dc_left_, dc_right_;
    Biquad hp_left_, hp_right_;
    bool fourth_order_;
    Biquad lp1_left_, lp1_right_, lp2_left_, lp2_right_;
    Decimator decimator_;
    double output_rate_;
    OnsetGate gate_;
    HapticsGateStats stats_;
    std::vector<StereoFrame> scratch_;
};

}  // namespace ow2ds
