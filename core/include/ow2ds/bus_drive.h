#pragma once

#include "ow2ds/haptics_dsp.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ow2ds {

struct Config;

// [haptics] drive = buses: the captured, gated mix still makes the signal
// (its timing and texture are sample-accurate), and the game's own Wwise
// mixer decides how much of it passes. Each Wwise audio frame (1024 samples
// at 48 kHz, about 47 a second) the selected buses' level is compared with
// the master bus's; music and voice that are not on those buses leave the
// selected share near zero, and the gain closes.
//
// Why not synthesize from the bus levels alone: metering gives one RMS and
// one peak per bus per 21 ms frame, so every hit would start on a frame edge
// and feel alike. Bus levels say what is playing; the captured sound says
// how it feels.

// Seen live in the game's log on 2026-12-12 (the T21 probe); "Master Audio
// Bus" returned AK_IDNotFound.
inline constexpr const char* kMasterBus = "MasterAudioBus";
// Seen live in the probe, peaking 0.1-0.3 while the menus were used.
inline constexpr const char* kUiBus = "UI";
inline constexpr std::size_t kMaxDriveBuses = 8;

struct BusDriveTuning {
    // Shares of the master's RMS (linear, 0-1). Ours: the game's music alone
    // read SFX/master 0.05, gunfire 0.7 and above.
    float share_floor = 0.15f;  // [haptics] drive_share_floor: at or under this, closed
    float share_full = 0.5f;    // [haptics] drive_share_full: at or over this, fully open
    // Ours. Fast open: Wwise meters a frame as it mixes it, so the level
    // leads the captured sound by the output latency and the gain is open
    // before the hit arrives. Slow close: the same lead would otherwise cut
    // the hit's tail.
    float attack_ms = 2.0f;      // [haptics] drive_attack_ms
    float release_ms = 120.0f;   // [haptics] drive_release_ms
    // Ours: about 12 Wwise frames without a master callback means the feed
    // stopped (the probe turned itself off, or the engine went away).
    float stale_ms = 250.0f;
    bool operator==(const BusDriveTuning&) const = default;
};

// The latest Wwise frame as the metering callbacks left it. The frame
// counts only ever grow; a count that did not move since the last reading
// means the bus did not call back.
struct BusShareReading {
    float master = 0.0f;
    std::uint32_t master_frames = 0;
    std::size_t count = 0;  // selected buses in use, at most kMaxDriveBuses
    std::array<float, kMaxDriveBuses> selected{};
    std::array<std::uint32_t, kMaxDriveBuses> selected_frames{};
};

// selected / master, clamped to 0-1; 0 under -80 dBFS or for non-finite input.
float bus_share(float selected, float master);
// 0 at or under share_floor, 1 at or over share_full, a straight line between.
float share_to_gain(float share, const BusDriveTuning& t);

// Turns readings into a smoothed gain on the 3 kHz haptic signal. update()
// and process() run on the capture thread; per sample, so the result does not
// depend on block size.
//
// Until the master has metered and at least one selected bus has metered
// once, and again whenever the master stops for stale_ms, the gain goes to 1:
// the plain gated mix, as with drive = mix. A selected bus that stops
// calling back while the master goes on counts as silent, since Wwise skips
// the callback of a bus with nothing playing.
class BusShareGain {
public:
    BusShareGain(double rate, const BusDriveTuning& t);
    void update(const BusShareReading& r);
    void process(std::span<StereoFrame> frames);  // in place
    bool live() const;
    float gain() const { return static_cast<float>(gain_); }

private:
    double attack_, release_;
    std::uint64_t stale_samples_;
    BusDriveTuning tuning_;
    double gain_ = 1.0;
    float target_ = 1.0f;  // from the latest reading, while live
    bool have_reading_ = false;
    bool selected_seen_ = false;
    std::uint32_t master_frames_ = 0;
    std::uint64_t since_master_ = 0;  // samples since the master's count moved
    std::array<std::uint32_t, kMaxDriveBuses> selected_frames_{};
    // The master frame at which each selected bus last called back.
    std::array<std::uint32_t, kMaxDriveBuses> selected_at_{};
};

// The buses the Wwise probe registers: the probe's own list when it is on,
// then the drive's buses, the master and (with ui_ticks) the UI bus when
// drive = buses in audio mode, each ID once
// (IDs ignore case) and at most kMaxProbeBuses. `master` and `selected` are
// indexes into `names`; master is npos and selected empty unless drive =
// buses.
struct BusPlan {
    std::vector<std::string> names;
    std::size_t master = static_cast<std::size_t>(-1);
    std::vector<std::size_t> selected;
    // The UI bus, for the ticks: npos unless drive = buses and ui_ticks.
    std::size_t ui = static_cast<std::size_t>(-1);
};
BusPlan plan_buses(const Config& c);
// Whether plan_buses gives the UI bus a slot, without allocating: for the
// sender's constructor, which must not throw.
bool ui_ticks_planned(const Config& c) noexcept;

}  // namespace ow2ds
