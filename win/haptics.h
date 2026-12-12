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
#include "ow2ds/haptics_dsp.h"
#include "ow2ds/haptics_ring.h"
#include "ow2ds/rumble_synth.h"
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
    explicit HapticsShared(const Config& c) : config(c) {}

    const Config config;
    // Audio haptics at kHapticsRate; capture thread in, sender thread out.
    // 1024 frames is a third of a second, far more than the latency trim
    // ever lets build up.
    HapticsRing<1024> ring;
    std::atomic<bool> capture_running{false};
    // XInputEnable(FALSE): the stream plays silence.
    std::atomic<bool> muted{false};
    std::atomic<std::uint32_t> rumble{0};  // low | high << 8

    // For the status line; senders add, the worker takes differences.
    std::atomic<std::uint64_t> sent{0};  // Bluetooth reports or USB buffers
    std::atomic<std::uint64_t> write_failures{0};
    std::atomic<std::uint32_t> peak_bits{0};  // float bits, max since last take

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
// ow2ds_tool haptics-test's fixed pattern.
std::unique_ptr<FrameSource> make_pattern_source();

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
