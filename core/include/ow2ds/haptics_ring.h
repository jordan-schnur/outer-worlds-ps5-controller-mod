#pragma once

#include "ow2ds/haptics_dsp.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>

namespace ow2ds {

// Haptic frames from the capture thread (the one producer) to the sender
// thread (the one consumer). Lock-free and fixed-size, so neither side ever
// allocates or waits.
//
// When the consumer asks for more than there is, the rest of its block is
// the last frame decaying to silence (about 11 ms time constant at
// kHapticsRate) rather than zeros, which would click, or a repeat of old
// frames, which would stutter.
template <std::size_t Capacity>
class HapticsRing {
    static_assert(Capacity > 0 && (Capacity & (Capacity - 1)) == 0, "power of two");

public:
    // Producer. Returns how many frames fitted; the rest are dropped, since
    // late haptics are worse than missing ones.
    std::size_t push(std::span<const StereoFrame> frames) {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        const std::size_t tail = tail_.load(std::memory_order_acquire);
        const std::size_t room = Capacity - (head - tail);
        const std::size_t n = frames.size() < room ? frames.size() : room;
        for (std::size_t i = 0; i < n; ++i) buffer_[(head + i) & (Capacity - 1)] = frames[i];
        head_.store(head + n, std::memory_order_release);
        return n;
    }

    // Consumer.
    std::size_t available() const {
        return head_.load(std::memory_order_acquire) - tail_.load(std::memory_order_relaxed);
    }

    // Consumer. Always fills `out` completely.
    void read(std::span<StereoFrame> out) {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        const std::size_t have = available();
        const std::size_t n = out.size() < have ? out.size() : have;
        for (std::size_t i = 0; i < n; ++i) out[i] = buffer_[(tail + i) & (Capacity - 1)];
        tail_.store(tail + n, std::memory_order_release);
        if (n > 0) last_ = out[n - 1];
        // The decay must end in silence even if a NaN was pushed.
        if (!(last_.left == last_.left)) last_.left = 0.0f;
        if (!(last_.right == last_.right)) last_.right = 0.0f;
        if (n == out.size()) return;
        underruns_.fetch_add(1, std::memory_order_relaxed);
        for (std::size_t i = n; i < out.size(); ++i) {
            last_.left *= kDecay;
            last_.right *= kDecay;
            if (last_.left > -kFloor && last_.left < kFloor) last_.left = 0.0f;
            if (last_.right > -kFloor && last_.right < kFloor) last_.right = 0.0f;
            out[i] = last_;
        }
    }

    // Consumer. Fills `out` with the last frame decaying, taking nothing from
    // the ring and counting no underrun: for a consumer that waits for a
    // cushion to build up before it reads again.
    void fade_out(std::span<StereoFrame> out) {
        for (StereoFrame& f : out) {
            last_.left *= kDecay;
            last_.right *= kDecay;
            if (last_.left > -kFloor && last_.left < kFloor) last_.left = 0.0f;
            if (last_.right > -kFloor && last_.right < kFloor) last_.right = 0.0f;
            f = last_;
        }
    }

    // Consumer. When more than max_frames wait, drops the oldest so that
    // keep_frames remain: bounds the delay between the game's sound and the
    // feel of it.
    void trim(std::size_t max_frames, std::size_t keep_frames) {
        const std::size_t have = available();
        if (have <= max_frames) return;
        tail_.store(tail_.load(std::memory_order_relaxed) + (have - keep_frames),
                    std::memory_order_release);
    }

    // Reads that ran dry; safe to read from any thread.
    std::uint64_t underruns() const { return underruns_.load(std::memory_order_relaxed); }

private:
    static constexpr float kDecay = 0.97f;
    static constexpr float kFloor = 1e-4f;

    StereoFrame buffer_[Capacity]{};
    std::atomic<std::size_t> head_{0};
    std::atomic<std::size_t> tail_{0};
    std::atomic<std::uint64_t> underruns_{0};
    StereoFrame last_{};  // consumer only
};

}  // namespace ow2ds
