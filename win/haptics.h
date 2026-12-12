#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "hid_transport.h"

#include "ow2ds/config.h"
#include "ow2ds/game_mix.h"
#include "ow2ds/haptics_dsp.h"
#include "ow2ds/haptics_ring.h"
#include "ow2ds/rumble_synth.h"
#include "ow2ds/shot_kick.h"
#include "ow2ds/xinput_map.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ow2ds::win {

// What the capture thread, the sender thread and the worker share. Every
// field is an atomic or the lock-free ring, so no thread waits on another.
// Allocated once and never freed in the DLL, like the Runtime.
struct HapticsShared {
    explicit HapticsShared(const Config& c) : config(c) {
        set_gain(c.haptics_gain);
        store_float(fatigue_bits, 1.0f);
    }

    const Config config;
    // Audio haptics at kHapticsRate; capture thread in, sender thread out.
    // 1024 frames is a third of a second, far more than the latency trim
    // ever lets build up.
    HapticsRing<1024> ring;
    std::atomic<bool> capture_running{false};
    // XInputEnable(FALSE): the stream plays silence.
    std::atomic<bool> muted{false};
    std::atomic<std::uint32_t> rumble{0};  // low | high << 8

    // From the pipe through the worker: `haptics pause` and the live
    // strength (`haptics gain`, else [haptics] gain).
    std::atomic<bool> paused{false};
    std::atomic<std::uint32_t> gain_bits{0};

    // For the status line; senders add, the worker takes differences.
    std::atomic<std::uint64_t> sent{0};  // Bluetooth reports or USB buffers
    std::atomic<std::uint64_t> write_failures{0};
    std::atomic<std::uint32_t> peak_bits{0};  // float bits, max since last take
    // Underruns while the last audio read carried signal, and while it was
    // silent: only the first kind can be felt.
    std::atomic<std::uint64_t> underruns_signal{0};
    std::atomic<std::uint64_t> underruns_silent{0};
    std::atomic<std::uint32_t> fatigue_bits{0};  // the mixer's current fatigue gain
    // The capture's gate: levels before and after it, and how long it was
    // open, since the last take.
    std::atomic<std::uint32_t> raw_peak_bits{0};
    std::atomic<std::uint32_t> gated_peak_bits{0};
    std::atomic<std::uint64_t> gate_open_frames{0};
    std::atomic<std::uint64_t> gate_frames{0};
    // [haptics] drive = buses: frames with the bus gain over half, of all.
    std::atomic<std::uint64_t> drive_open_frames{0};
    std::atomic<std::uint64_t> drive_frames{0};
    // UI ticks played since the last take, and whether they may play: the
    // effects switch and the game's vibration setting, not the pause.
    std::atomic<std::uint64_t> ui_ticks{0};
    std::atomic<bool> ui_ticks_allowed{true};

    // [haptics] shot_kick: the current train of kicks, worker in, sender out.
    ShotTrainBox shot;

    // The log's latency line (T21): each stage's delay, any thread in, the
    // worker takes them every status interval. Seconds on now_seconds().
    LatencyStat capture_age;     // a captured packet's first frame, from the audio engine to our read
    LatencyStat ring_wait;       // frames waiting in the ring when the sender reads
    LatencyStat bus_age;         // the bus levels' age when the capture applies them
    LatencyStat rumble_delay;    // the game's XInputSetState to the first report carrying it
    LatencyStat kick_delay;      // the fire press to the first report carrying its kick
    // The latest change the game asked for and when (double bits); the
    // sender times only a change to exactly this level, so changes the
    // worker makes itself (timeout, effects off) are not counted.
    // One word, so the level and its time are read together: microseconds
    // on now_seconds() in the low 48 bits, low | high << 8 above.
    std::atomic<std::uint64_t> rumble_request{0};
    void note_rumble_request(Rumble r, double at) noexcept;

    void set_gain(float g) noexcept { store_float(gain_bits, g); }
    float gain() const noexcept { return load_float(gain_bits); }
    static void store_float(std::atomic<std::uint32_t>& a, float v) noexcept;
    static float load_float(const std::atomic<std::uint32_t>& a) noexcept;
    // Keeps the largest non-negative value since the last take_max.
    static void note_max(std::atomic<std::uint32_t>& a, float v) noexcept;
    static float take_max(std::atomic<std::uint32_t>& a) noexcept;

    void set_rumble(Rumble r) noexcept {
        rumble.store(static_cast<std::uint32_t>(r.low) | static_cast<std::uint32_t>(r.high) << 8,
                     std::memory_order_relaxed);
    }
    Rumble current_rumble() const noexcept {
        const std::uint32_t v = rumble.load(std::memory_order_relaxed);
        return Rumble{static_cast<std::uint8_t>(v & 0xFF), static_cast<std::uint8_t>(v >> 8)};
    }
    void note_peak(float level) noexcept;
    float take_peak() noexcept;
};

// Supplies haptic frames at kHapticsRate to a sender. Called only from the
// sender's thread.
class FrameSource {
public:
    virtual ~FrameSource() = default;
    virtual void fill(std::span<StereoFrame> out) = 0;
};

// The game: captured audio from the ring plus the game's rumble, synthesized
// and mixed, silent while muted.
std::unique_ptr<FrameSource> make_game_source(HapticsShared& shared);
// ow2ds_tool haptics-file: frames already through the capture-side chain,
// played through the same mixer as the game's (strength, ceiling, fatigue),
// then silence.
std::unique_ptr<FrameSource> make_frames_source(std::vector<StereoFrame> frames,
                                                HapticsShared& shared);
// ow2ds_tool haptics-test's fixed pattern.
std::unique_ptr<FrameSource> make_pattern_source();
// ow2ds_tool shot-kick: the game's mix with each kick followed by the sound
// and rumble `t` describes; the kicks come from `shared.shot`.
std::unique_ptr<FrameSource> make_rehearsal_source(HapticsShared& shared, const RehearsalTuning& t);

// A running haptics stream on its own thread. Destroying it stops the thread
// and waits for it, which is bounded by one HID write timeout.
class HapticsSender {
public:
    virtual ~HapticsSender() = default;
    // True once the stream has given up (repeated write failures, a lost
    // audio endpoint); the owner should fall back to classic rumble.
    virtual bool failed() const noexcept = 0;
    // "Bluetooth 0x32 reports" or the USB endpoint's name and channel count.
    virtual const std::string& description() const noexcept = 0;
};

// Bluetooth: 0x32 reports through the transport, which must outlive the
// sender. Never fails to start unless a thread cannot be created.
std::unique_ptr<HapticsSender> start_bluetooth_sender(HidTransport& transport,
                                                      std::unique_ptr<FrameSource> source,
                                                      HapticsShared& shared, std::string& why);

// USB: the pad's own audio endpoint, actuators on channels 3 and 4. Waits up
// to two seconds (on the calling thread, which must not be a game thread)
// for the endpoint to start; nullptr with `why` set when it does not.
std::unique_ptr<HapticsSender> start_usb_sender(const HidDeviceInfo& info,
                                                std::unique_ptr<FrameSource> source,
                                                HapticsShared& shared, std::string& why);

}  // namespace ow2ds::win
