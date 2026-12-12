#include "ow2ds/ui_ticks.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ow2ds {

UiTickDetector::UiTickDetector(const UiTickTuning& t)
    : threshold_(t.threshold),
      rise_(static_cast<float>(std::pow(10.0, t.rise_db / 20.0))),
      decay_(std::exp(-1000.0 / (kWwiseFrameRate * std::max(1.0f, t.average_ms)))),
      min_gap_(static_cast<std::uint32_t>(std::ceil(t.min_interval_ms * kWwiseFrameRate / 1000.0))) {}

bool UiTickDetector::on_frame(float peak, std::uint32_t master_frames) {
    if (!std::isfinite(peak) || peak < 0.0f) peak = 0.0f;
    const std::uint32_t elapsed = started_ ? master_frames - last_master_ : 1;
    started_ = true;
    last_master_ = master_frames;
    // The bus called nothing back in between: it was idle, so what it played
    // before has ended. Decay the average over the gap as if it read 0.
    if (elapsed > 1) {
        average_ *= std::pow(decay_, static_cast<double>(elapsed - 1));
        if (elapsed > 2) armed_ = true;
    }
    if (!armed_ && peak < 0.5f * tick_peak_) armed_ = true;
    const bool gap_ok = !ticked_ || master_frames - last_tick_ >= min_gap_;
    const bool tick = armed_ && gap_ok && peak >= threshold_ &&
                      peak >= rise_ * static_cast<float>(average_);
    if (tick) {
        ticked_ = true;
        last_tick_ = master_frames;
        armed_ = false;
        tick_peak_ = peak;
    }
    average_ = peak + (average_ - peak) * decay_;
    return tick;
}

TickSynth::TickSynth(double rate, const UiTickTuning& t)
    : rate_(rate),
      gain_(t.gain),
      hz_(t.tick_hz),
      length_(std::max(1, static_cast<int>(std::lround(rate * t.tick_ms / 1000.0)))),
      at_(length_) {}

void TickSynth::trigger() { at_ = 0; }

float TickSynth::next() {
    if (at_ >= length_) return 0.0f;
    const double n = at_++;
    const double window = std::sin(std::numbers::pi * (n + 0.5) / length_);
    const double carrier = std::sin(2.0 * std::numbers::pi * hz_ * n / rate_);
    return static_cast<float>(gain_ * window * carrier);
}

}  // namespace ow2ds
