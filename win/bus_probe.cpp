#include "bus_probe.h"

#include "log.h"
#include "wwise_api.h"

#include "ow2ds/bus_drive.h"
#include "ow2ds/wwise_probe.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace ow2ds::win {
namespace {

using namespace ow2ds::win::ak;

constexpr int kFlags = AK_EnableBusMeter_Peak | AK_EnableBusMeter_RMS;
constexpr DWORD kTickMs = 1000;
// Our numbers. Init.bnk, which defines the buses, loads after the engine
// starts; until it does a bus may not be found, so failures are retried for
// a while. Every second for five minutes is about 250 KB of a 1 MB log.
constexpr int kFirstAttemptAfterS = 5;
constexpr int kRetryEveryS = 30;
constexpr int kRetryForS = 300;
constexpr int kDenseLogForS = 300;
constexpr int kSparseLogEveryS = 30;

// Shared with the callback on Wwise's audio thread. g_api is written once,
// before g_accepting is first set; the meters and counters are lock-free.
WwiseApi g_api;
std::atomic<bool> g_accepting{false};
BusMeter g_meters[kMaxProbeBuses];
std::atomic<std::uint32_t> g_faults{0};
std::atomic<std::uint32_t> g_layout_mismatches{0};
std::atomic<std::uint32_t> g_bad_pointers{0};
// [haptics] drive = buses: which meters are the master and the selected
// buses. Written once before g_drive_ready is set, read-only after.
std::size_t g_master_slot = 0;
std::size_t g_selected_slots[kMaxDriveBuses] = {};
std::size_t g_selected_count = 0;
std::atomic<bool> g_drive_ready{false};
std::size_t g_ui_slot = 0;
// QPC ticks of the master bus's latest callback, for the latency line.
std::atomic<std::int64_t> g_master_qpc{0};
std::atomic<bool> g_ui_ready{false};
bool g_log_levels = true;

// Audio thread. Copies the engine's vectors into locals first, so a bad
// pointer faults here, inside the guard, rather than in noexcept code.
void meter(AkBusMeteringCallbackInfo* info) {
    if (info == nullptr || !g_accepting.load(std::memory_order_acquire)) return;
    const auto slot = reinterpret_cast<std::uintptr_t>(info->pCookie);
    if (slot == 0 || slot > kMaxProbeBuses) return;
    // The flags we asked for come back in the struct. Anything else means
    // the layout is not 2021.1's, and nothing else in it can be trusted.
    // Wwise may OR in flags other registrants or the project asked for.
    if ((info->eMeteringFlags & kFlags) != kFlags) {
        g_accepting.store(false, std::memory_order_release);
        g_layout_mismatches.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    BusMeter& m = g_meters[slot - 1];
    if (g_drive_ready.load(std::memory_order_acquire) && slot - 1 == g_master_slot) {
        LARGE_INTEGER c{};
        QueryPerformanceCounter(&c);
        g_master_qpc.store(c.QuadPart, std::memory_order_relaxed);
    }
    unsigned channels = info->channelConfig & 0xFFu;
    void* metering = info->pMetering;
    if (metering == nullptr || channels == 0 || channels > kMaxMeterChannels) {
        m.record(nullptr, nullptr, channels);
        return;
    }
    void* const* vtable = *static_cast<void* const* const*>(metering);
    void* get_peak = g_api.in_image(vtable) ? vtable[kMeteringGetPeakSlot] : nullptr;
    void* get_rms = g_api.in_image(vtable) ? vtable[kMeteringGetRmsSlot] : nullptr;
    if (!g_api.in_image(get_peak) || !g_api.in_image(get_rms)) {
        g_accepting.store(false, std::memory_order_release);
        g_bad_pointers.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    const float* peak = reinterpret_cast<MeteringVectorFn>(get_peak)(metering);
    const float* rms = reinterpret_cast<MeteringVectorFn>(get_rms)(metering);
    float peak_copy[kMaxMeterChannels];
    float rms_copy[kMaxMeterChannels];
    for (unsigned i = 0; i < channels; ++i) {
        peak_copy[i] = peak != nullptr ? peak[i] : 0.0f;
        rms_copy[i] = rms != nullptr ? rms[i] : 0.0f;
    }
    m.record(peak != nullptr ? peak_copy : nullptr, rms != nullptr ? rms_copy : nullptr, channels);
}

// Called by Wwise on its audio thread every audio frame for each registered
// bus: no allocation, locks or logging.
void on_bus_metering(AkBusMeteringCallbackInfo* info) {
#if defined(_MSC_VER)
    __try {
        meter(info);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Stop at once rather than fault every frame until the probe
        // thread's next tick unregisters.
        g_accepting.store(false, std::memory_order_release);
        g_faults.fetch_add(1, std::memory_order_relaxed);
    }
#else
    meter(info);
#endif
}

struct Bus {
    std::string name;
    std::uint32_t id = 0;
    bool registered = false;
    // Logged with the bus's first callbacks, for choosing how to map its
    // channels to the two actuators.
    bool channels_logged = false;
};

const char* yes_no(const void* p) { return p != nullptr ? "yes" : "no"; }

void log_exports() {
    log().write(
        "wwise: %d of %d exports found (IsInitialized %s, GetSampleRate %s, GetAudioSettings %s, "
        "GetIDFromString %s, RegisterBusMeteringCallback %s, RegisterCaptureCallback %s)",
        g_api.found, WwiseApi::kExpected, yes_no(reinterpret_cast<void*>(g_api.is_initialized)),
        yes_no(reinterpret_cast<void*>(g_api.get_sample_rate)),
        yes_no(reinterpret_cast<void*>(g_api.get_audio_settings)),
        yes_no(reinterpret_cast<void*>(g_api.get_id_from_string)),
        yes_no(reinterpret_cast<void*>(g_api.register_bus_metering)),
        yes_no(g_api.register_capture_callback));
}

// False when the engine is not one we understand; the reason is logged.
bool engine_plausible(std::vector<Bus>& buses) {
    AkAudioSettings settings{};
    AKRESULT settings_result = 0;
    std::uint32_t rate = 0;
    if (!guarded_get_audio_settings(g_api, settings, settings_result) ||
        !guarded_get_sample_rate(g_api, rate)) {
        log().write("wwise probe off: reading the audio settings faulted");
        return false;
    }
    log().write("wwise: sound engine up; GetAudioSettings %s, %u samples per frame at %u Hz; "
                "GetSampleRate %u Hz",
                akresult_name(settings_result), settings.uNumSamplesPerFrame,
                settings.uNumSamplesPerSecond, rate);
    if (settings_result != AK_Success ||
        !wwise_settings_plausible(settings.uNumSamplesPerFrame, settings.uNumSamplesPerSecond, rate)) {
        log().write("wwise probe off: the audio settings are not what Wwise 2021.1 reports");
        return false;
    }
    // GetIDFromString is a pure hash, so the engine and our FNV-1 must agree
    // on every name; if not, this is not the Wwise these declarations are for.
    for (Bus& b : buses) {
        std::uint32_t id = 0;
        if (!guarded_get_id(g_api, b.name.c_str(), id)) {
            log().write("wwise probe off: GetIDFromString faulted");
            return false;
        }
        if (id != wwise_id(b.name)) {
            log().write("wwise probe off: GetIDFromString(\"%s\") is 0x%08x, expected 0x%08x",
                        b.name.c_str(), id, wwise_id(b.name));
            return false;
        }
        b.id = id;
    }
    return true;
}

// Tries every bus not yet registered. `report_failures` logs the AKRESULT of
// each failure too; later retries log only new successes. False on a fault.
bool register_buses(std::vector<Bus>& buses, bool report_failures) {
    for (std::size_t i = 0; i < buses.size(); ++i) {
        Bus& b = buses[i];
        if (b.registered) continue;
        AKRESULT r = 0;
        void* cookie = reinterpret_cast<void*>(static_cast<std::uintptr_t>(i + 1));
        if (!guarded_register_bus_metering(g_api, b.id, &on_bus_metering, kFlags, cookie, r)) {
            log().write("wwise probe off: RegisterBusMeteringCallback faulted on %s", b.name.c_str());
            return false;
        }
        // AK_Success may only mean the request was queued; a bus is shown
        // to exist by its callbacks, which the level lines report.
        b.registered = r == AK_Success;
        if (b.registered || report_failures)
            log().write("wwise: bus %s (0x%08x): %s (%d)", b.name.c_str(), b.id, akresult_name(r), r);
    }
    return true;
}

void unregister_buses(std::vector<Bus>& buses) {
    g_accepting.store(false, std::memory_order_release);
    for (Bus& b : buses) {
        if (!b.registered) continue;
        AKRESULT r = 0;
        if (!guarded_register_bus_metering(g_api, b.id, nullptr, 0, nullptr, r)) return;
        b.registered = false;
    }
}

int count_registered(const std::vector<Bus>& buses) {
    int n = 0;
    for (const Bus& b : buses) n += b.registered ? 1 : 0;
    return n;
}

void log_levels(std::vector<Bus>& buses) {
    std::vector<BusLevelReport> report;
    for (std::size_t i = 0; i < buses.size(); ++i) {
        Bus& b = buses[i];
        const BusMeter::Reading r = g_meters[i].take();
        if (!b.registered) continue;
        if (r.callbacks > 0 && !b.channels_logged) {
            b.channels_logged = true;
            log().write("wwise: bus %s is live, %u channels", b.name.c_str(), r.channels);
        }
        report.push_back({b.name, r.peak, r.rms, r.callbacks});
    }
    const std::string line = format_bus_levels(report);
    if (!line.empty()) log().write("%s", line.c_str());
}

// Returns when the engine stops (false: the caller waits for it again) or
// when the probe turns itself off on any sign of trouble (true).
bool watch(std::vector<Bus>& buses) {
    for (int s = 1;; ++s) {
        Sleep(kTickMs);
        const std::uint32_t trouble = g_faults.load() + g_layout_mismatches.load() + g_bad_pointers.load();
        if (trouble != 0) {
            log().write("wwise probe off: %u faults, %u layout mismatches, %u bad pointers in the callback",
                        g_faults.load(), g_layout_mismatches.load(), g_bad_pointers.load());
            unregister_buses(buses);
            return true;
        }
        bool up = false;
        if (!guarded_is_initialized(g_api, up)) {
            log().write("wwise probe off: IsInitialized faulted");
            g_accepting.store(false, std::memory_order_release);
            return true;
        }
        if (!up) {
            // Term drops every registration with the engine's buses.
            g_accepting.store(false, std::memory_order_release);
            for (Bus& b : buses) b.registered = false;
            log().write("wwise: sound engine stopped; waiting for it to start again");
            return false;
        }
        if (s <= kRetryForS && s % kRetryEveryS == 0 && count_registered(buses) < static_cast<int>(buses.size())) {
            if (!register_buses(buses, false)) {
                unregister_buses(buses);
                return true;
            }
            if (s + kRetryEveryS > kRetryForS)
                log().write("wwise: %d of %u buses accepted; no more retries", count_registered(buses),
                            static_cast<unsigned>(buses.size()));
        }
        if (g_log_levels && (s <= kDenseLogForS || s % kSparseLogEveryS == 0)) log_levels(buses);
    }
}

void run(std::vector<Bus>& buses) {
    log_exports();
    if (!g_api.usable()) {
        log().write("wwise probe off: the game does not export what the probe needs (Wwise 2021.1)");
        return;
    }
    if (!kWwiseCallsGuarded) {
        // Without SEH a misread struct or vtable would fault on Wwise's
        // audio thread and take the game down; only the MSVC build probes.
        log().write("wwise probe off: this build cannot guard engine calls (mingw); use the MSVC build");
        return;
    }
    for (;;) {
        bool up = false;
        while (!up) {
            if (!guarded_is_initialized(g_api, up)) {
                log().write("wwise probe off: IsInitialized faulted");
                return;
            }
            if (!up) Sleep(kTickMs);
        }
        Sleep(kFirstAttemptAfterS * kTickMs);
        if (!engine_plausible(buses)) return;
        g_accepting.store(true, std::memory_order_release);
        if (!register_buses(buses, true)) {
            unregister_buses(buses);
            return;
        }
        log().write("wwise: %d of %u buses accepted; a bus is live once it shows in the level lines",
                    count_registered(buses), static_cast<unsigned>(buses.size()));
        if (watch(buses)) return;
    }
}

DWORD WINAPI probe_main(void* param) {
    auto* buses = static_cast<std::vector<Bus>*>(param);
    try {
        run(*buses);
    } catch (...) {
        g_accepting.store(false, std::memory_order_release);
        log().write("wwise probe stopped after an unexpected error");
    }
    // Not freed: a callback may still hold a cookie naming a slot, and the
    // list is small and made once.
    return 0;
}

}  // namespace

void start_bus_probe(const Config& config) noexcept {
    // g_api and the slot tables are plain data the callback and the capture
    // thread read; a second start would rewrite them under live readers.
    static std::atomic<bool> started{false};
    try {
        const BusPlan plan = plan_buses(config);
        if (plan.names.empty() || started.exchange(true)) return;
        auto* buses = new std::vector<Bus>();
        for (const std::string& name : plan.names) buses->push_back({name, 0, false});
        g_log_levels = config.haptics_wwise_probe;
        g_api = resolve_wwise_api();
        if (plan.master < plan.names.size() && !plan.selected.empty()) {
            g_master_slot = plan.master;
            for (std::size_t at : plan.selected) {
                if (g_selected_count == kMaxDriveBuses) break;
                g_selected_slots[g_selected_count++] = at;
            }
            g_drive_ready.store(true, std::memory_order_release);
            if (plan.ui < plan.names.size()) {
                g_ui_slot = plan.ui;
                g_ui_ready.store(true, std::memory_order_release);
            }
        }
        HANDLE thread = CreateThread(nullptr, 0, &probe_main, buses, 0, nullptr);
        if (thread == nullptr) {
            g_drive_ready.store(false, std::memory_order_release);
            g_ui_ready.store(false, std::memory_order_release);
            log().write("wwise probe thread did not start (error %lu)", GetLastError());
            delete buses;
            return;
        }
        CloseHandle(thread);
    } catch (...) {
        log().write("wwise probe did not start");
    }
}

bool read_bus_drive(BusShareReading& out) noexcept {
    if (!g_drive_ready.load(std::memory_order_acquire)) return false;
    // Frame counts first: each meter stores its level before its count, so
    // a count read here is never newer than the level read after it.
    out.master_frames = g_meters[g_master_slot].frames();
    out.master = g_meters[g_master_slot].latest_rms();
    out.count = g_selected_count;
    for (std::size_t i = 0; i < g_selected_count; ++i) {
        const BusMeter& m = g_meters[g_selected_slots[i]];
        out.selected_frames[i] = m.frames();
        out.selected[i] = m.latest_rms();
    }
    return true;
}

double bus_level_age() noexcept {
    const std::int64_t at = g_master_qpc.load(std::memory_order_relaxed);
    if (at == 0) return -1.0;
    static const double frequency = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return static_cast<double>(f.QuadPart);
    }();
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return static_cast<double>(c.QuadPart - at) / frequency;
}

bool read_ui_bus(float& peak, std::uint32_t& ui_frames, std::uint32_t& master_frames) noexcept {
    if (!g_ui_ready.load(std::memory_order_acquire)) return false;
    master_frames = g_meters[g_master_slot].frames();
    ui_frames = g_meters[g_ui_slot].frames();
    peak = g_meters[g_ui_slot].latest_peak();
    return true;
}

}  // namespace ow2ds::win
