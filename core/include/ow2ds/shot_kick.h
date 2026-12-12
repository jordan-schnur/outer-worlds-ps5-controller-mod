#pragma once

#include "ow2ds/trigger_program.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <limits>
#include <optional>

namespace ow2ds {

// [haptics] shot_kick: the player's own shot felt in the actuators at the
// moment the game is shown the fire trigger's press (the click of the
// break), instead of whenever the game's sound or rumble for it arrives.
// The DLL cannot see the game fire; it fires on the press the game is shown
// and schedules further rounds from the weapon's known interval, like the
// trigger program's kicks (docs/trigger-feel.md).

struct ShotKickTuning {
    // The defaults are the values the IC played on 2026-12-12 (T43): "Guns
    // feel perfect!".
    bool enabled = true;  // [haptics] shot_kick
    // A kick of amplitude 8 (the feel table's top) has this amplitude; the
    // decay starts at once, so it peaks at about 0.6 of it at 40 Hz.
    float gain = 0.8f;  // [haptics] shot_kick_gain
    // Ours: how long after the last kick the captured sound stays ducked, so
    // the same shot's sound, which arrives later, is not felt as a second
    // kick. Covers the capture path (T21: about 45 ms from capture to
    // report) plus a shot sound's length; not measured per weapon.
    float duck_tail_ms = 200.0f;  // [haptics] shot_kick_duck_ms
    // Ours (T40): every kick at least this share of the gain, so a light
    // weapon's kick is not lost under the sound: gain * (floor + (1 - floor)
    // * amplitude / 8). With 0.6 a light weapon still kicks, and the kick
    // stays moderate across weapons: the IC asked for timing, not strength.
    float floor = 0.6f;  // [haptics] shot_kick_floor
    // Ours (T40): a weapon's kick below this frequency plays at it. The feel
    // table's kicks run 36-58 Hz; 20 is shot_train's own clamp, so no change.
    float min_hz = 20.0f;  // [haptics] shot_kick_min_hz
    // How far the captured sound is held down in the shot's window; 60 or
    // more is silence, so the on-time kick is the only thing felt for the
    // player's own shot. Audio leading haptics is the less tolerated
    // direction (docs/research/haptics.md 5.2). Only with the gate on, as
    // the ducker runs only then.
    float duck_db = 60.0f;  // [haptics] shot_kick_duck_db
    // How far the game's own rumble is held down in the shot's window, for a
    // game that rumbles for the player's shot after the kick (this one does:
    // 56 rumble changes in 10 s of firing, 2026-12-12). 0: untouched.
    float rumble_duck_db = 60.0f;  // [haptics] shot_kick_rumble_duck_db
    bool operator==(const ShotKickTuning&) const = default;
};

enum class ShotEdge : std::uint8_t { Press, Release };

// A train of kicks: `count` of them (-1: until `stop`, at most the program's
// 5 s) every `interval_ms` from `start`, each a decaying sine at `hz`
// lasting `length_ms`. Times are seconds on the DLL's monotonic clock. A kick
// that began before `stop` plays out. count 0 is no train.
struct ShotTrain {
    std::uint32_t id = 0;
    std::int32_t count = 0;
    double start = 0.0;
    double stop = std::numeric_limits<double>::infinity();
    std::int32_t interval_ms = 0;
    float hz = 0.0f;
    float amplitude = 0.0f;
    float length_ms = 0.0f;
    float duck_tail_ms = 0.0f;
    // The tuning's depths, carried with the train so the sender follows a
    // live change from the next shot on.
    float duck_db = 0.0f;
    float rumble_duck_db = 0.0f;
    bool operator==(const ShotTrain&) const = default;
};

// The train a firing edge starts, from the weapon's triggerfeel line, or
// none. Presses start semi-automatic (one kick), automatic (until released)
// and burst (its rounds) trains; releases start charge (one) and burst-charge
// (its rounds) trains, since the program assumes those fire on release.
// Melee never kicks.
std::optional<ShotTrain> shot_train(const FeelSpec& spec, ShotEdge edge, double at,
                                    const ShotKickTuning& t);

// Which kick of the train is playing at `t`, or -1.
int kick_index_at(const ShotTrain& train, double t);
// The train's signal at `t`, the same on both actuators.
float shot_kick_sample(const ShotTrain& train, double t);
// True from the train's start until duck_tail_ms after its last kick ends
// (while an automatic is held, until it is released).
bool shot_duck_window(const ShotTrain& train, double t);

// The worker's half: the fire trigger's program as of this tick.
struct ShotInputs {
    std::uint32_t presses = 0;   // TriggerProgram::presses()
    std::uint32_t releases = 0;  // TriggerProgram::releases()
    double pressed_at = 0.0;
    double released_at = 0.0;
    bool firing = false;  // the program is in Firing now
    FeelSpec feel;
    bool has_feel = false;
    // Kicks may play: not paused over the pipe, effects and the game's own
    // vibration setting on.
    bool allowed = false;
    double now = 0.0;
};

// The fire trigger's program as the tracker reads it.
ShotInputs shot_inputs(const TriggerProgram& fire, bool allowed, double now);

// Turns the program's edge counters into trains: one per new press (or
// release, for charge modes), an automatic's stop at its release or when the
// program stops firing for another reason (an Off base), and any train's
// stop when kicks stop being allowed. Returns the train to publish when it
// changed. The first update only records the counters, so edges from before
// (an earlier connection) never kick.
class ShotTracker {
public:
    explicit ShotTracker(const ShotKickTuning& t) : tuning_(t) {}
    // A live settings change: trains from the next edge on use it, and
    // turning it off stops a running train at the next update.
    void set_tuning(const ShotKickTuning& t) { tuning_ = t; }
    std::optional<ShotTrain> update(const ShotInputs& in);

private:
    ShotKickTuning tuning_;
    bool primed_ = false;
    std::uint32_t presses_ = 0;
    std::uint32_t releases_ = 0;
    std::uint32_t next_id_ = 0;
    ShotTrain train_;
};

// The sender's half: which train plays, shifted so a new one starts with its
// first kick whole in the next report (the press was seen a little earlier).
// A new train waits while a kick of the current one is still playing, so no
// kick is cut; one whose start is long past (a sender that started after
// it) is taken silently.
class ShotPlayer {
public:
    // The press-to-report delay of a newly adopted train, else negative.
    double offer(const ShotTrain& t, double now);
    float sample(double t) const { return shot_kick_sample(train_, t - shift_); }
    bool duck(double t) const { return shot_duck_window(train_, t - shift_); }
    const ShotTrain& train() const { return train_; }
    double shift() const { return shift_; }

private:
    ShotTrain train_;
    double shift_ = 0.0;
};

// One writer (the worker), any readers (the haptics sender): a sequence lock
// over atomic words, so a reader never sees half a train and never waits.
class ShotTrainBox {
public:
    void store(const ShotTrain& t) noexcept;
    // False when a write kept interrupting the read; try again next fill.
    bool load(ShotTrain& out) const noexcept;

private:
    static constexpr std::size_t kWords = 7;
    std::atomic<std::uint32_t> seq_{0};
    std::array<std::atomic<std::uint64_t>, kWords> words_{};
};

// Delays between two stages, from any thread: count, mean and max since the
// last take, for the log's latency line. Lock-free.
class LatencyStat {
public:
    struct Summary {
        std::uint64_t count = 0;
        double mean_ms = 0.0;
        double max_ms = 0.0;
    };
    void add(double seconds) noexcept;  // negative or non-finite: ignored
    Summary take() noexcept;

private:
    std::atomic<std::uint64_t> count_{0};
    std::atomic<std::uint64_t> sum_us_{0};
    std::atomic<std::uint64_t> max_us_{0};
};

}  // namespace ow2ds
