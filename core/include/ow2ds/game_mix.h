#pragma once

#include "ow2ds/config.h"
#include "ow2ds/haptics_dsp.h"
#include "ow2ds/haptics_gate.h"
#include "ow2ds/haptics_ring.h"
#include "ow2ds/rumble_synth.h"
#include "ow2ds/shot_kick.h"
#include "ow2ds/ui_ticks.h"
#include "ow2ds/xinput_map.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace ow2ds {

// The haptics sender's mix for the game (T40), out of the Windows sender so
// the host tests and `ow2ds_tool shot-kick` run the same code: the captured
// sound through AudioPathMixer, the game's rumble synthesized, the player's
// shot kick on top of the rumble, and the UI tick after the mixer.

struct GameMixInputs {
    Rumble rumble{0, 0};
    float gain = 1.0f;  // the live strength
    bool paused = false;  // the Lua mod's haptics pause
    bool muted = false;   // XInputEnable(FALSE)
    // Effects on and the game's own vibration setting on.
    bool ticks_allowed = true;
};

class GameMix {
public:
    // Allocates nothing.
    GameMix(double rate, const Config& c);
    // The latest train from the worker; the press-to-report delay of a train
    // newly taken, else negative.
    double offer_shot(const ShotTrain& t, double now) { return shot_.offer(t, now); }
    void trigger_tick() { tick_.trigger(); }
    // `audio` and `out` are the same length; frame i is at now + i / rate.
    void mix(std::span<const StereoFrame> audio, std::span<StereoFrame> out, double now,
             const GameMixInputs& in);
    float fatigue_gain() const { return mixer_.fatigue_gain(); }
    const ShotPlayer& shot() const { return shot_; }

private:
    double rate_;
    RumbleSynth synth_;
    AudioPathMixer mixer_;
    TickSynth tick_;
    ShotPlayer shot_;
    double rumble_attack_, rumble_release_;
    double rumble_gain_ = 1.0;
};

// A shot duck of this many dB or more is silence.
inline constexpr float kShotDuckSilentDb = 60.0f;
double shot_duck_gain(float db);

// How much captured sound the sender lets wait in the ring, in frames:
// whenever more than max_backlog wait it drops the oldest down to keep, and
// after running dry it waits for prime before reading again.
struct RingTarget {
    std::size_t max_backlog = 0;
    std::size_t keep = 0;
    std::size_t prime = 0;
};
// [haptics] ring_ms, clamped to 16-64 ms. 32 gives the sender's constants
// from before T40: 192, 96, 64.
RingTarget ring_target(float ms, double rate);

// The sender's side of the ring: trim, prime, read, and note an underrun.
class RingReader {
public:
    explicit RingReader(RingTarget t) : t_(t) {}
    struct Result {
        bool read = false;         // false: still priming, `out` is the fade
        std::size_t waiting = 0;   // frames in the ring when it read
        bool underrun = false;     // the read ran dry; priming again
    };
    template <std::size_t N>
    Result read(HapticsRing<N>& ring, std::span<StereoFrame> out) {
        Result r;
        ring.trim(t_.max_backlog, t_.keep);
        if (priming_ && ring.available() < t_.prime) {
            ring.fade_out(out);
            return r;
        }
        priming_ = false;
        r.read = true;
        r.waiting = ring.available();
        const std::uint64_t before = ring.underruns();
        ring.read(out);
        if (ring.underruns() != before) {
            priming_ = true;
            r.underrun = true;
        }
        return r;
    }
    // The capture stopped: build the cushion again when it restarts.
    void reset() { priming_ = true; }

private:
    RingTarget t_;
    bool priming_ = true;
};

// `ow2ds_tool shot-kick`: what the game would send some time after the
// player's shot, made up so the kick can be judged against it with no game.
struct RehearsalTuning {
    float audio_delay_ms = 70.0f;  // kick start to the shot's sound in the ring
    float audio_level = 0.7f;      // its peak in the ring, before strength
    float audio_ms = 80.0f;
    float audio_hz = 55.0f;
    float rumble_delay_ms = 40.0f;  // kick start to the game's rumble for it
    float rumble_level = 0.0f;      // 0 to 1 on both motors; 0: none
    float rumble_ms = 100.0f;
};

class ShotRehearsal {
public:
    explicit ShotRehearsal(const RehearsalTuning& t) : t_(t) {}
    // Notes the kicks of the player's train that start in the `frames`
    // frames from `now`. Call before audio_at and rumble_at for them.
    void schedule(const ShotPlayer& p, double now, std::size_t frames, double rate);
    float audio_at(double t) const;
    Rumble rumble_at(double t) const;
    std::uint64_t kicks() const { return kicks_; }

private:
    static constexpr std::size_t kKept = 16;
    RehearsalTuning t_;
    std::array<double, kKept> starts_{};
    std::uint64_t kicks_ = 0;
    std::uint32_t last_id_ = 0;
    int last_index_ = -1;
};

}  // namespace ow2ds
