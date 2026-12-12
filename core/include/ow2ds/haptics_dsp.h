#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ow2ds {

// One sample per actuator, full scale +-1.
struct StereoFrame {
    float left = 0.0f;
    float right = 0.0f;
    bool operator==(const StereoFrame&) const = default;
};

// The rate of the Bluetooth haptics stream, and of everything between the
// capture and the senders.
inline constexpr double kHapticsRate = 3000.0;

// RBJ cookbook biquad. Runs in double: at 48 kHz a 200 Hz pole sits close to
// the unit circle, where float coefficients lose the response.
class Biquad {
public:
    static Biquad lowpass(double cutoff_hz, double sample_rate, double q = 0.7071067811865476);
    float process(float x);
    void reset();

private:
    double b0_ = 1, b1_ = 0, b2_ = 0, a1_ = 0, a2_ = 0;
    double x1_ = 0, x2_ = 0, y1_ = 0, y2_ = 0;
};

// First-order high-pass at about 10 Hz: removes offsets that would push an
// actuator to one side without being felt.
class DcBlocker {
public:
    explicit DcBlocker(double sample_rate, double cutoff_hz = 10.0);
    float process(float x);

private:
    double r_;
    double x1_ = 0, y1_ = 0;
};

float mono_mix(float left, float right);

// Folds one interleaved frame of any channel count (Windows order: FL, FR,
// FC, LFE, then surrounds) to the two actuators. Centre and LFE go to both
// sides because that is where most of a game's weight is; surrounds fold
// onto their side.
StereoFrame downmix_to_stereo(std::span<const float> channels);

// Identity up to 0.5, then a tanh knee approaching 1. Monotonic, odd, never
// beyond +-1, NaN becomes 0: an overdriven signal saturates instead of
// wrapping round to the opposite sign.
float soft_limit(float x);

std::int8_t to_int8(float x);    // +-1 to +-127
std::int16_t to_int16(float x);  // +-1 to +-32767
float int16_to_float(std::int16_t x);

// Averages each block of `factor` frames into one. Keeps its partial block
// between calls, so the output does not depend on how input is chunked.
class Decimator {
public:
    explicit Decimator(int factor);
    void process(std::span<const StereoFrame> in, std::vector<StereoFrame>& out);

private:
    int factor_;
    int count_ = 0;
    double sum_left_ = 0, sum_right_ = 0;
};

// The other way, for the USB actuators at 48 kHz: `factor` frames out per
// frame in, a straight line from the previous input to this one. The signal
// is already low-passed far below 1.5 kHz, so a line is close enough.
class Upsampler {
public:
    explicit Upsampler(int factor);
    void process(std::span<const StereoFrame> in, std::vector<StereoFrame>& out);

private:
    int factor_;
    StereoFrame previous_{};
};

// True when `rate` is a whole multiple of kHapticsRate, which the decimator
// needs to keep the haptic stream at exactly 3 kHz.
bool haptics_input_rate_supported(double rate);

// Captured game audio to the haptic signal at kHapticsRate: DC block,
// low-pass, decimate, gain. Not limited here; the mixer limits once, after
// rumble is added.
class AudioHapticsProcessor {
public:
    AudioHapticsProcessor(double input_rate, float gain, float lowpass_hz);
    // Appends the output frames to `out`. A non-finite input sample counts
    // as silence, so one bad sample from a driver cannot leave the filters'
    // state NaN for good.
    void process(std::span<const StereoFrame> in, std::vector<StereoFrame>& out);
    double output_rate() const { return output_rate_; }

private:
    DcBlocker dc_left_, dc_right_;
    Biquad lp_left_, lp_right_;
    Decimator decimator_;
    float gain_;
    double output_rate_;
    std::vector<StereoFrame> scratch_;
};

// Audio haptics plus synthesized rumble, limited.
StereoFrame mix_haptics(StereoFrame audio, StereoFrame rumble, float rumble_mix);

}  // namespace ow2ds
