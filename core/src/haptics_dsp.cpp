#include "ow2ds/haptics_dsp.h"

#include <algorithm>
#include <cmath>

namespace ow2ds {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr float kKnee = 0.5f;

int decimation_factor(double input_rate) {
    const long f = std::lround(input_rate / kHapticsRate);
    return f < 1 ? 1 : static_cast<int>(f);
}

}  // namespace

Biquad Biquad::lowpass(double cutoff_hz, double sample_rate, double q) {
    Biquad b;
    const double w0 = 2.0 * kPi * cutoff_hz / sample_rate;
    const double cw = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    const double a0 = 1.0 + alpha;
    b.b0_ = (1.0 - cw) / 2.0 / a0;
    b.b1_ = (1.0 - cw) / a0;
    b.b2_ = b.b0_;
    b.a1_ = -2.0 * cw / a0;
    b.a2_ = (1.0 - alpha) / a0;
    return b;
}

float Biquad::process(float x) {
    const double y = b0_ * x + b1_ * x1_ + b2_ * x2_ - a1_ * y1_ - a2_ * y2_;
    x2_ = x1_;
    x1_ = x;
    y2_ = y1_;
    y1_ = y;
    return static_cast<float>(y);
}

void Biquad::reset() { x1_ = x2_ = y1_ = y2_ = 0.0; }

DcBlocker::DcBlocker(double sample_rate, double cutoff_hz)
    : r_(std::exp(-2.0 * kPi * cutoff_hz / sample_rate)) {}

float DcBlocker::process(float x) {
    const double y = x - x1_ + r_ * y1_;
    x1_ = x;
    y1_ = y;
    return static_cast<float>(y);
}

float mono_mix(float left, float right) { return 0.5f * (left + right); }

StereoFrame downmix_to_stereo(std::span<const float> c) {
    if (c.empty()) return {};
    if (c.size() == 1) return {c[0], c[0]};
    StereoFrame f{c[0], c[1]};
    constexpr float kSide = 0.7071f;
    if (c.size() > 2) {
        f.left += kSide * c[2];
        f.right += kSide * c[2];
    }
    if (c.size() > 3) {
        f.left += kSide * c[3];
        f.right += kSide * c[3];
    }
    for (std::size_t i = 4; i < c.size(); ++i) {
        ((i % 2 == 0) ? f.left : f.right) += kSide * c[i];
    }
    return f;
}

float soft_limit(float x) {
    if (std::isnan(x)) return 0.0f;
    const float a = std::fabs(x);
    if (a <= kKnee) return x;
    const double over = (static_cast<double>(a) - kKnee) / (1.0 - kKnee);
    const float y = static_cast<float>(kKnee + (1.0 - kKnee) * std::tanh(over));
    const float limited = std::min(y, 1.0f);
    return x < 0.0f ? -limited : limited;
}

std::int8_t to_int8(float x) {
    if (std::isnan(x)) return 0;
    const float v = std::clamp(x, -1.0f, 1.0f) * 127.0f;
    return static_cast<std::int8_t>(std::lround(v));
}

std::int16_t to_int16(float x) {
    if (std::isnan(x)) return 0;
    const float v = std::clamp(x, -1.0f, 1.0f) * 32767.0f;
    return static_cast<std::int16_t>(std::lround(v));
}

float int16_to_float(std::int16_t x) { return static_cast<float>(x) / 32768.0f; }

Decimator::Decimator(int factor) : factor_(factor < 1 ? 1 : factor) {}

void Decimator::process(std::span<const StereoFrame> in, std::vector<StereoFrame>& out) {
    for (const StereoFrame& f : in) {
        sum_left_ += f.left;
        sum_right_ += f.right;
        if (++count_ < factor_) continue;
        out.push_back({static_cast<float>(sum_left_ / factor_),
                       static_cast<float>(sum_right_ / factor_)});
        count_ = 0;
        sum_left_ = sum_right_ = 0.0;
    }
}

Upsampler::Upsampler(int factor) : factor_(factor < 1 ? 1 : factor) {}

void Upsampler::process(std::span<const StereoFrame> in, std::vector<StereoFrame>& out) {
    for (const StereoFrame& f : in) {
        for (int i = 1; i <= factor_; ++i) {
            const float w = static_cast<float>(i) / static_cast<float>(factor_);
            out.push_back({previous_.left + (f.left - previous_.left) * w,
                           previous_.right + (f.right - previous_.right) * w});
        }
        previous_ = f;
    }
}

bool haptics_input_rate_supported(double rate) {
    if (!(rate >= kHapticsRate)) return false;
    const double factor = rate / kHapticsRate;
    return factor == std::floor(factor);
}

AudioHapticsProcessor::AudioHapticsProcessor(double input_rate, float gain, float lowpass_hz)
    : dc_left_(input_rate),
      dc_right_(input_rate),
      lp_left_(Biquad::lowpass(lowpass_hz, input_rate)),
      lp_right_(Biquad::lowpass(lowpass_hz, input_rate)),
      decimator_(decimation_factor(input_rate)),
      gain_(gain),
      output_rate_(input_rate / decimation_factor(input_rate)) {}

void AudioHapticsProcessor::process(std::span<const StereoFrame> in,
                                    std::vector<StereoFrame>& out) {
    scratch_.clear();
    scratch_.reserve(in.size());
    for (const StereoFrame& f : in) {
        const float l = std::isfinite(f.left) ? f.left : 0.0f;
        const float r = std::isfinite(f.right) ? f.right : 0.0f;
        scratch_.push_back({lp_left_.process(dc_left_.process(l)),
                            lp_right_.process(dc_right_.process(r))});
    }
    const std::size_t first = out.size();
    decimator_.process(scratch_, out);
    for (std::size_t i = first; i < out.size(); ++i) {
        out[i].left *= gain_;
        out[i].right *= gain_;
    }
}

StereoFrame mix_haptics(StereoFrame audio, StereoFrame rumble, float rumble_mix) {
    return {soft_limit(audio.left + rumble.left * rumble_mix),
            soft_limit(audio.right + rumble.right * rumble_mix)};
}

}  // namespace ow2ds
