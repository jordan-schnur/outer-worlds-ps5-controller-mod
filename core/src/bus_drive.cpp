#include "ow2ds/bus_drive.h"

#include "ow2ds/config.h"
#include "ow2ds/wwise_probe.h"

#include <algorithm>
#include <cmath>

namespace ow2ds {
namespace {

// -80 dBFS: below this both buses are silence, and a share of silence would
// be noise.
constexpr float kSilence = 1e-4f;
// Wwise calls the buses back one after another in each frame, in an order we
// do not know; a selected bus counts as current if it called back within
// this many master frames.
constexpr std::uint32_t kCurrentFrames = 2;

double coefficient(double rate, double ms) {
    if (ms <= 0.0) return 0.0;
    return std::exp(-1.0 / (rate * ms / 1000.0));
}

// The drive only shapes captured sound, which exists in audio mode only.
bool drive_planned(const Config& c) noexcept {
    return c.haptics_drive == HapticsDrive::Buses && c.haptics_mode == HapticsMode::Audio;
}

}  // namespace

bool ui_ticks_planned(const Config& c) noexcept { return drive_planned(c) && c.haptics_ui_ticks.enabled; }

float bus_share(float selected, float master) {
    if (!std::isfinite(selected) || !std::isfinite(master) || selected <= 0.0f) return 0.0f;
    const float whole = std::max(master, selected);
    if (whole < kSilence) return 0.0f;
    return std::clamp(selected / whole, 0.0f, 1.0f);
}

float share_to_gain(float share, const BusDriveTuning& t) {
    if (t.share_full <= t.share_floor) return share > t.share_floor ? 1.0f : 0.0f;
    return std::clamp((share - t.share_floor) / (t.share_full - t.share_floor), 0.0f, 1.0f);
}

BusShareGain::BusShareGain(double rate, const BusDriveTuning& t)
    : attack_(coefficient(rate, t.attack_ms)),
      release_(coefficient(rate, t.release_ms)),
      stale_samples_(static_cast<std::uint64_t>(std::max(1.0, rate * t.stale_ms / 1000.0))),
      tuning_(t) {}

void BusShareGain::update(const BusShareReading& r) {
    if (r.master_frames != master_frames_) {
        master_frames_ = r.master_frames;
        since_master_ = 0;
        have_reading_ = true;
    }
    const std::size_t count = std::min(r.count, kMaxDriveBuses);
    float level = 0.0f;
    for (std::size_t i = 0; i < count; ++i) {
        if (r.selected_frames[i] != selected_frames_[i]) {
            selected_frames_[i] = r.selected_frames[i];
            selected_at_[i] = master_frames_;
            selected_seen_ = true;
        }
        if (selected_frames_[i] == 0) continue;  // never called back
        if (master_frames_ - selected_at_[i] > kCurrentFrames) continue;  // went quiet
        const float v = r.selected[i];
        if (std::isfinite(v) && v > level) level = v;
    }
    target_ = share_to_gain(bus_share(level, r.master), tuning_);
}

bool BusShareGain::live() const {
    return have_reading_ && selected_seen_ && since_master_ < stale_samples_;
}

void BusShareGain::process(std::span<StereoFrame> frames) {
    for (StereoFrame& f : frames) {
        if (since_master_ < stale_samples_) ++since_master_;
        const bool live_now = live();
        const double target = live_now ? target_ : 1.0;
        // Falling back is a fade at the release rate: a step to the full mix
        // would be felt as a jolt.
        const double c = live_now && target > gain_ ? attack_ : release_;
        gain_ = target + (gain_ - target) * c;
        const auto g = static_cast<float>(gain_);
        f.left *= g;
        f.right *= g;
    }
}

BusPlan plan_buses(const Config& c) {
    BusPlan plan;
    const bool drive = drive_planned(c);
    std::vector<std::uint32_t> ids;
    auto add = [&](const std::string& name) -> std::size_t {
        const std::uint32_t id = wwise_id(name);
        for (std::size_t i = 0; i < ids.size(); ++i)
            if (ids[i] == id) return i;
        ids.push_back(id);
        plan.names.push_back(name);
        return plan.names.size() - 1;
    };
    std::vector<std::string> drive_names;
    if (drive) {
        for (const std::string& n : c.haptics_drive_buses) {
            if (drive_names.size() == kMaxDriveBuses) break;
            drive_names.push_back(n);
        }
    }
    // The drive's buses and the master always get a slot; the probe's list
    // gives way.
    const bool ui = ui_ticks_planned(c);
    const std::size_t reserved = drive ? drive_names.size() + 1 + (ui ? 1 : 0) : 0;
    if (c.haptics_wwise_probe) {
        for (const std::string& n : c.haptics_wwise_probe_buses) {
            if (plan.names.size() + reserved >= kMaxProbeBuses) break;
            add(n);
        }
    }
    if (!drive) return plan;
    for (const std::string& n : drive_names) {
        const std::size_t at = add(n);
        if (std::find(plan.selected.begin(), plan.selected.end(), at) == plan.selected.end())
            plan.selected.push_back(at);
    }
    plan.master = add(kMasterBus);
    if (ui) plan.ui = add(kUiBus);
    return plan;
}

}  // namespace ow2ds
