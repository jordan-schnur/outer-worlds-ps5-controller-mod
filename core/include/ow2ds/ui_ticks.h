#pragma once

#include <cstdint>

namespace ow2ds {

// [haptics] drive = buses: a light tick for each sound on the game's UI bus
// (menu moves and confirms), which the onset gate never lets through: in
// the T21 probe UI peaked at 0.1-0.3 against gunfire's 0.7-0.98 on SFX. It
// has its own path after the pause fade, so it is felt in the main menu and
// while the game is paused.

// Wwise's frame rate in this game: 1024 samples at 48 kHz (T21 probe).
inline constexpr double kWwiseFrameRate = 48000.0 / 1024.0;

struct UiTickTuning {
    bool enabled = true;      // [haptics] ui_ticks
    // Ours. A light tick: half the haptic ceiling of 0.5.
    float gain = 0.25f;       // [haptics] ui_tick_gain
    // Ours: a UI bus peak (linear) under this is not a click. Menu clicks
    // peaked at 0.1-0.3 in the probe.
    float threshold = 0.05f;  // [haptics] ui_tick_threshold
    // Ours: how far a peak must stand above the bus's own recent average, so
    // music or a looping ambience on the bus does not tick.
    float rise_db = 9.0f;     // [haptics] ui_tick_rise_db
    // Ours: about three Wwise frames; holding a direction scrolls at most
    // about 10 a second in most menus.
    float min_interval_ms = 60.0f;
    // Ours: a short burst at 200 Hz, about two and a half cycles under a
    // half-sine window. A tick, not a buzz.
    float tick_hz = 200.0f;
    float tick_ms = 12.0f;
    // Ours: the recent average's time constant.
    float average_ms = 500.0f;
    bool operator==(const UiTickTuning&) const = default;
};

// One call per new UI bus frame with its loudest channel's peak and the
// master's frame count then, so a gap in which the idle bus did not call
// back is known. True when this frame should tick.
class UiTickDetector {
public:
    explicit UiTickDetector(const UiTickTuning& t);
    bool on_frame(float peak, std::uint32_t master_frames);

private:
    float threshold_;
    float rise_;
    double decay_;  // per Wwise frame
    std::uint32_t min_gap_;
    double average_ = 0.0;
    bool started_ = false;
    std::uint32_t last_master_ = 0;
    std::uint32_t last_tick_ = 0;
    bool ticked_ = false;
    // After a tick, the level must fall below half the tick's peak (or the
    // bus go idle) before the next one: a long sound ticks once.
    bool armed_ = true;
    float tick_peak_ = 0.0f;
};

// The tick itself at the haptic rate: both actuators get next().
class TickSynth {
public:
    TickSynth(double rate, const UiTickTuning& t);
    void trigger();  // restarts a tick in progress rather than adding one
    float next();

private:
    double rate_;
    float gain_;
    double hz_;
    int length_;
    int at_;
};

}  // namespace ow2ds
