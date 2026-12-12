#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ow2ds {

// The portable half of the Wwise bus metering probe: bus name lists, IDs,
// plausibility checks, the per-bus meter the audio-thread callback writes,
// and the log line. The engine calls live in win/wwise_api.

// Each bus takes a preallocated meter, so the list is bounded.
inline constexpr std::size_t kMaxProbeBuses = 48;
// Longer than any bus name in the game's mixer; a longer entry is a typo.
inline constexpr std::size_t kMaxBusNameLength = 63;
// Wwise allows up to 255 channels, but no output bus of a PC game has more
// than a 7.1.4 layout; more than this means the struct was misread.
inline constexpr unsigned kMaxMeterChannels = 32;

// Comma-separated names, trimmed. Empty entries, entries over
// kMaxBusNameLength and names whose ID repeats an earlier one (IDs ignore
// case) are dropped, and the list stops at kMaxProbeBuses.
std::vector<std::string> parse_bus_names(std::string_view text);

// Wwise's ID for a name: the 32-bit FNV-1 hash of the ASCII-lowercased
// bytes, which is what AK::SoundEngine::GetIDFromString returns. The probe
// compares the two to check that the game's engine behaves like 2021.1.
std::uint32_t wwise_id(std::string_view name);

// AKRESULT's enumerator name (Wwise 2021.1), or "unknown".
const char* akresult_name(int result);

// AkAudioSettings and GetSampleRate as a 2021.1 engine reports them: a
// power-of-two frame of 128 to 4096 samples, a rate of 8 to 192 kHz, and the
// two rates agreeing. Anything else means the layout or the version differs.
bool wwise_settings_plausible(std::uint32_t samples_per_frame, std::uint32_t settings_rate,
                              std::uint32_t sample_rate);

// One bus's levels between two reads. record() runs on Wwise's audio thread
// (the one writer) and take() on the probe thread (the one reader); both are
// lock-free and never allocate.
class BusMeter {
public:
    struct Reading {
        float peak = 0.0f;  // loudest channel's linear peak, highest since the last take
        float rms = 0.0f;   // loudest channel's linear RMS, highest since the last take
        std::uint32_t callbacks = 0;
        unsigned channels = 0;  // as of the last callback
    };

    // `peak` and `rms` are the engine's per-channel vectors, either may be
    // null. Values that are not finite, negative or implausibly large are
    // ignored, as is everything when `channels` is 0 or over
    // kMaxMeterChannels. Every call counts as a callback.
    void record(const float* peak, const float* rms, unsigned channels) noexcept;
    Reading take() noexcept;
    // For [haptics] drive = buses, independent of take(): the loudest
    // channel's RMS in the last callback (0 when it gave none) and the
    // number of callbacks since start, which only grows. latest_peak() likewise,
    // for the UI ticks.
    float latest_rms() const noexcept { return latest_rms_.load(std::memory_order_relaxed); }
    float latest_peak() const noexcept { return latest_peak_.load(std::memory_order_relaxed); }
    std::uint32_t frames() const noexcept { return frames_.load(std::memory_order_acquire); }

private:
    std::atomic<float> peak_{0.0f};
    std::atomic<float> rms_{0.0f};
    std::atomic<std::uint32_t> callbacks_{0};
    std::atomic<unsigned> channels_{0};
    std::atomic<float> latest_rms_{0.0f};
    std::atomic<float> latest_peak_{0.0f};
    std::atomic<std::uint32_t> frames_{0};
};

struct BusLevelReport {
    std::string name;
    float peak = 0.0f;
    float rms = 0.0f;
    std::uint32_t callbacks = 0;
};

// The log truncates a line at 1 KB including its timestamp.
inline constexpr std::size_t kMaxBusLevelLine = 960;

// "wwise buses (peak/rms, callbacks): SFX 0.500/0.100 94, ..." with only the
// buses that had callbacks; empty when none did. Buses that would take it
// past kMaxBusLevelLine are left out and the line ends in " ...".
std::string format_bus_levels(const std::vector<BusLevelReport>& buses);

// The probe's default candidate list: the mixer folders seen in the game's
// object dump, then common bus names. Which are real buses is what the probe
// finds out.
std::vector<std::string> default_probe_buses();

}  // namespace ow2ds
