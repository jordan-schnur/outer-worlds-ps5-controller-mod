#include "ow2ds/wwise_probe.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace ow2ds {
namespace {

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && is_space(s.front())) s.remove_prefix(1);
    while (!s.empty() && is_space(s.back())) s.remove_suffix(1);
    return s;
}

// +40 dB over full scale. A mixing bus can run hot, but not this hot; a
// bigger number is a misread pointer or a broken frame.
constexpr float kMaxPlausibleLevel = 100.0f;

float loudest(const float* values, unsigned channels) {
    float out = 0.0f;
    if (values == nullptr) return out;
    for (unsigned i = 0; i < channels; ++i) {
        const float v = values[i];
        if (!std::isfinite(v) || v < 0.0f || v > kMaxPlausibleLevel) continue;
        if (v > out) out = v;
    }
    return out;
}

void store_max(std::atomic<float>& slot, float value) {
    float seen = slot.load(std::memory_order_relaxed);
    while (value > seen && !slot.compare_exchange_weak(seen, value, std::memory_order_relaxed)) {
    }
}

}  // namespace

std::vector<std::string> parse_bus_names(std::string_view text) {
    std::vector<std::string> out;
    std::vector<std::uint32_t> ids;
    while (!text.empty() && out.size() < kMaxProbeBuses) {
        const std::size_t comma = text.find(',');
        const std::string_view name = trim(text.substr(0, comma));
        text = comma == std::string_view::npos ? std::string_view{} : text.substr(comma + 1);
        if (name.empty() || name.size() > kMaxBusNameLength) continue;
        const std::uint32_t id = wwise_id(name);
        bool seen = false;
        for (std::uint32_t other : ids) seen = seen || other == id;
        if (seen) continue;
        ids.push_back(id);
        out.emplace_back(name);
    }
    return out;
}

std::uint32_t wwise_id(std::string_view name) {
    std::uint32_t hash = 2166136261u;
    for (char c : name) {
        unsigned char b = static_cast<unsigned char>(c);
        if (b >= 'A' && b <= 'Z') b = static_cast<unsigned char>(b - 'A' + 'a');
        hash *= 16777619u;
        hash ^= b;
    }
    return hash;
}

const char* akresult_name(int result) {
    // Only the values a registration or a query can plausibly return; the
    // numbers are from AkTypes.h of the 2021.1.5 SDK.
    switch (result) {
        case 0: return "AK_NotImplemented";
        case 1: return "AK_Success";
        case 2: return "AK_Fail";
        case 3: return "AK_PartialSuccess";
        case 4: return "AK_NotCompatible";
        case 14: return "AK_InvalidID";
        case 15: return "AK_IDNotFound";
        case 31: return "AK_InvalidParameter";
        case 52: return "AK_InsufficientMemory";
        case 77: return "AK_Busy";
        case 93: return "AK_DeviceNotFound";
        default: return "unknown";
    }
}

bool wwise_settings_plausible(std::uint32_t samples_per_frame, std::uint32_t settings_rate,
                              std::uint32_t sample_rate) {
    const bool power_of_two = samples_per_frame != 0 && (samples_per_frame & (samples_per_frame - 1)) == 0;
    if (!power_of_two || samples_per_frame < 128 || samples_per_frame > 4096) return false;
    if (settings_rate < 8000 || settings_rate > 192000) return false;
    return settings_rate == sample_rate;
}

void BusMeter::record(const float* peak, const float* rms, unsigned channels) noexcept {
    callbacks_.fetch_add(1, std::memory_order_relaxed);
    const bool usable = channels != 0 && channels <= kMaxMeterChannels;
    const float rms_now = usable ? loudest(rms, channels) : 0.0f;
    const float peak_now = usable ? loudest(peak, channels) : 0.0f;
    latest_rms_.store(rms_now, std::memory_order_relaxed);
    latest_peak_.store(peak_now, std::memory_order_relaxed);
    // After the level, so a reader that sees the new count sees its level.
    frames_.fetch_add(1, std::memory_order_release);
    if (!usable) return;
    channels_.store(channels, std::memory_order_relaxed);
    store_max(peak_, peak_now);
    store_max(rms_, rms_now);
}

BusMeter::Reading BusMeter::take() noexcept {
    Reading r;
    r.peak = peak_.exchange(0.0f, std::memory_order_relaxed);
    r.rms = rms_.exchange(0.0f, std::memory_order_relaxed);
    r.callbacks = callbacks_.exchange(0, std::memory_order_relaxed);
    r.channels = channels_.load(std::memory_order_relaxed);
    return r;
}

std::string format_bus_levels(const std::vector<BusLevelReport>& buses) {
    static constexpr std::string_view kPrefix = "wwise buses (peak/rms, callbacks): ";
    static constexpr std::string_view kMore = " ...";
    std::string out;
    for (const BusLevelReport& b : buses) {
        if (b.callbacks == 0) continue;
        char buf[160];
        std::snprintf(buf, sizeof(buf), "%s%s %.3f/%.3f %u", out.empty() ? "" : ", ",
                      b.name.c_str(), static_cast<double>(b.peak), static_cast<double>(b.rms),
                      static_cast<unsigned>(b.callbacks));
        if (kPrefix.size() + out.size() + std::strlen(buf) + kMore.size() > kMaxBusLevelLine) {
            out += kMore;
            break;
        }
        out += buf;
    }
    if (out.empty()) return out;
    return std::string(kPrefix) + out;
}

std::vector<std::string> default_probe_buses() {
    return {"MasterAudioBus", "New", "SFX", "BR", "BroadcastRouter", "VO", "Vox", "2DVOX",
            "3DVOX", "2DV", "PlayerHeadset", "3DV", "Barks", "Chatter", "Conversation",
            "LoudSpeaker", "RDO", "WorldRadio", "Multibands", "MusicMB", "Verb_wu", "Verb",
            "Master Audio Bus", "Music", "MUS", "Weapons", "Weapon", "Impacts", "Foley",
            "Ambience", "AMB", "UI"};
}

}  // namespace ow2ds
