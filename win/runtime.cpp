#include "runtime.h"

#include <cmath>
#include <cstring>

#include "audio_capture.h"
#include "bus_probe.h"
#include "haptics.h"
#include "hid_transport.h"
#include "log.h"
#include "pipe_server.h"
#include "win_util.h"

#include "ow2ds/device.h"
#include "ow2ds/rate_limit.h"
#include "ow2ds/settings.h"
#include "ow2ds/slot.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

namespace ow2ds::win {
namespace {

// The briefing's hot-plug requirement: about once a second without a pad.
constexpr double kDiscoveryInterval = 1.0;
constexpr DWORD kIdleSleepMs = 100;
// The first read of a tick waits this long; it paces the loop when the pad
// is quiet (about 250 Hz, the pad's own report rate).
constexpr int kReadTimeoutMs = 4;
// Further reads in the same tick do not wait, so reports queued while a write
// was in flight are drained instead of lagging behind.
constexpr int kMaxReadsPerTick = 8;
// Bounded so the game's exit is never held up by a pad that stopped
// answering.
constexpr DWORD kExitWriteTimeoutMs = 50;
constexpr double kStatusInterval = 10.0;
// dbt.h's DBT_DEVNODES_CHANGED: "a device was added or removed", with no
// details, which is what Windows itself broadcasts on a HID arrival.
constexpr WPARAM kDbtDevNodesChanged = 0x0007;

constexpr std::uint64_t kAnswerSeen = 1ull << 63;
constexpr std::uint64_t kAnswerDualSense = 1ull << 62;

struct PostContext {
    DWORD pid;
    int posted;
};

BOOL CALLBACK post_device_change(HWND window, LPARAM param) {
    auto* ctx = reinterpret_cast<PostContext*>(param);
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    // PostMessage, never SendMessage: the worker must not wait on the game's
    // window thread.
    if (pid == ctx->pid && PostMessageW(window, WM_DEVICECHANGE, kDbtDevNodesChanged, 0)) {
        ++ctx->posted;
    }
    return TRUE;
}

// Tells our own process's top-level windows that devices changed, so a game
// that re-checks controllers only on that message looks again.
int notify_device_change() {
    PostContext ctx{GetCurrentProcessId(), 0};
    EnumWindows(&post_device_change, reinterpret_cast<LPARAM>(&ctx));
    return ctx.posted;
}

void log_status(const DeviceStats& now, const DeviceStats& before, std::uint64_t calls,
                const std::string& haptics) {
    log().write("status: %llu successful XInputGetState answers as the DualSense, %llu reports "
                "read, %llu not parsed, %llu writes, %llu write failures%s",
                static_cast<unsigned long long>(calls),
                static_cast<unsigned long long>(now.reports_read - before.reports_read),
                static_cast<unsigned long long>(now.parse_failures - before.parse_failures),
                static_cast<unsigned long long>(now.writes - before.writes),
                static_cast<unsigned long long>(now.write_failures - before.write_failures),
                haptics.c_str());
}

const char* connection_name(Connection c) { return c == Connection::Usb ? "USB" : "Bluetooth"; }

const char* pad_name(USHORT product_id) {
    return product_id == kDualSenseEdgeProductId ? "DualSense Edge" : "DualSense";
}

// Names of the settings in `changed`, comma-separated, with "(after a
// restart)" on those that are not live.
std::string describe_changes(const std::vector<const SettingDef*>& changed, const Config& now) {
    std::string out;
    for (const SettingDef* d : changed) {
        if (!out.empty()) out += ", ";
        out += setting_id(*d) + " = " + setting_text(*d, now);
        if (d->apply != SettingApply::Live) out += " (after a restart)";
    }
    return out;
}

constexpr double kIniCheckInterval = 1.0;
constexpr std::size_t kMaxLoggedProblems = 20;

// settings_lock_ is held around code that allocates; if that throws, the
// lock must still be released or every later settings line would block.
class SettingsLock {
public:
    SettingsLock(SRWLOCK& lock, bool exclusive) : lock_(lock), exclusive_(exclusive) {
        if (exclusive_) AcquireSRWLockExclusive(&lock_);
        else AcquireSRWLockShared(&lock_);
    }
    ~SettingsLock() {
        if (exclusive_) ReleaseSRWLockExclusive(&lock_);
        else ReleaseSRWLockShared(&lock_);
    }
    SettingsLock(const SettingsLock&) = delete;
    SettingsLock& operator=(const SettingsLock&) = delete;

private:
    SRWLOCK& lock_;
    bool exclusive_;
};

}  // namespace

Runtime::Runtime(const Config& config, std::wstring ini_path)
    : start_config_(config), ini_path_(std::move(ini_path)), settings_(config) {
    InitializeSRWLock(&lock_);
    InitializeSRWLock(&settings_lock_);
    pad_.touchpad_as_back = config.touchpad_as_back;
    rumble_enabled_ = config.rumble_enabled;
    rumble_scale_ = config.rumble_scale;
}

Runtime* Runtime::start(const Config& config, std::wstring ini_path) noexcept {
    // The copies below allocate (the probe's bus list), so a failure must
    // not escape this noexcept function.
    Runtime* rt = nullptr;
    try {
        rt = new Runtime(config, std::move(ini_path));
    } catch (...) {
        return nullptr;
    }
    if (!rt->ini_path_.empty()) {
        rt->ini_time_.store(file_write_time(rt->ini_path_));
        try {
            rt->pack_.set_ini_text(read_text_file(rt->ini_path_).value_or(std::string{}));
        } catch (...) {
            // A pack's saved values are lost for this session, nothing more.
        }
    }
    rt->exit_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    rt->first_discovery_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (config.haptics_mode == HapticsMode::Audio) {
        // Without it the mod still works with classic rumble.
        // Copies the config too; on failure haptics stay off as before.
        try {
            rt->haptics_ = new HapticsShared(config);
        } catch (...) {
        }
    }
    HANDLE worker = CreateThread(nullptr, 0, &Runtime::worker_main, rt, 0, nullptr);
    if (worker == nullptr) {
        delete rt;
        return nullptr;
    }
    CloseHandle(worker);
    // Without the pipe the pad still works with default triggers and light
    // bar, so a pipe thread failure is logged rather than fatal.
    HANDLE pipe = CreateThread(nullptr, 0, &Runtime::pipe_main, rt, 0, nullptr);
    if (pipe == nullptr) {
        log().write("pipe thread did not start (error %lu); pipe commands unavailable",
                    GetLastError());
    } else {
        CloseHandle(pipe);
    }
    // Optional too: without it, settings change only through ow2ds.ini.
    HANDLE settings = CreateThread(nullptr, 0, &Runtime::settings_pipe_main, rt, 0, nullptr);
    if (settings == nullptr) {
        log().write("settings pipe thread did not start (error %lu); live settings only via ow2ds.ini",
                    GetLastError());
    } else {
        CloseHandle(settings);
    }
    return rt;
}

bool Runtime::wait_first_discovery(DWORD timeout_ms) noexcept {
    if (first_discovery_ == nullptr) return false;
    return WaitForSingleObject(first_discovery_, timeout_ms) == WAIT_OBJECT_0;
}

void Runtime::note_get_state(DWORD user_index, bool ex, bool dualsense, DWORD result) noexcept {
    if (dualsense && result == ERROR_SUCCESS) {
        answered_present_.fetch_add(1, std::memory_order_relaxed);
    } else if (!dualsense && user_index == dualsense_slot(start_config_.slot)) {
        answered_absent_.fetch_add(1, std::memory_order_relaxed);
    }
    if (user_index >= kXInputUserCount) return;
    std::uint64_t expected = 0;
    const std::uint64_t answer = kAnswerSeen | (dualsense ? kAnswerDualSense : 0) | result;
    first_answer_[user_index][ex ? 1 : 0].compare_exchange_strong(expected, answer,
                                                                  std::memory_order_relaxed);
}

std::uint64_t Runtime::answers_for(bool present) const noexcept {
    return present ? answered_present_.load(std::memory_order_relaxed)
                   : answered_absent_.load(std::memory_order_relaxed);
}

void Runtime::tick_notifier(PresenceNotifier& notifier, bool present, double now) {
    if (!notifier.due(now, answers_for(present))) return;
    const int windows = notify_device_change();
    log().write("device-change notice %d posted to %d window(s)", notifier.sent(), windows);
}

void Runtime::log_first_answers() {
    for (std::uint32_t i = 0; i < kXInputUserCount; ++i) {
        for (int ex = 0; ex < 2; ++ex) {
            if (first_answer_logged_[i][ex]) continue;
            const std::uint64_t a = first_answer_[i][ex].load(std::memory_order_relaxed);
            if (a == 0) continue;
            first_answer_logged_[i][ex] = true;
            log().write("first %s for user %u: answered %s, result %lu",
                        ex ? "XInputGetStateEx (ordinal 100)" : "XInputGetState", i,
                        (a & kAnswerDualSense) ? "as the DualSense" : "by the system DLL",
                        static_cast<unsigned long>(a & 0xFFFFFFFFu));
        }
    }
}

PadSnapshot Runtime::snapshot() const noexcept {
    AcquireSRWLockShared(&lock_);
    PadSnapshot s = pad_;
    ReleaseSRWLockShared(&lock_);
    return s;
}

void Runtime::set_rumble(const XInputVibration& vibration) noexcept {
    const double now = now_seconds();
    AcquireSRWLockExclusive(&lock_);
    const Rumble before = last_requested_;
    last_vibration_ = vibration;
    last_requested_ = game_rumble(vibration);
    rumble_.request(last_requested_, now);
    const Rumble requested = last_requested_;
    ReleaseSRWLockExclusive(&lock_);
    // For the latency line: when the game asked for a new level, so the
    // sender can time the report that first carries it. Games repeat the
    // same request every frame; only a change counts.
    if (haptics_ != nullptr && (requested.low != before.low || requested.high != before.high))
        haptics_->note_rumble_request(requested, now);
}

Rumble Runtime::game_rumble(const XInputVibration& vibration) const noexcept {
    // mode = off: the game's rumble goes nowhere.
    if (start_config_.haptics_mode == HapticsMode::Off) return Rumble{0, 0};
    return to_rumble(vibration, rumble_enabled_, rumble_scale_);
}

void Runtime::set_xinput_enabled(bool enabled) noexcept {
    const double now = now_seconds();
    AcquireSRWLockExclusive(&lock_);
    pad_.xinput_enabled = enabled;
    rumble_.set_enabled(enabled, now);
    ReleaseSRWLockExclusive(&lock_);
    if (haptics_ != nullptr) haptics_->muted.store(!enabled, std::memory_order_relaxed);
}

void Runtime::post_command(const Command& command) noexcept {
    AcquireSRWLockExclusive(&lock_);
    try {
        pipe_events_.push_command(command);
    } catch (...) {
        // Out of memory: the line is lost, the game is not.
    }
    ReleaseSRWLockExclusive(&lock_);
}

void Runtime::post_client_gone() noexcept {
    AcquireSRWLockExclusive(&lock_);
    try {
        pipe_events_.push_client_gone();
    } catch (...) {
    }
    ReleaseSRWLockExclusive(&lock_);
}

DWORD WINAPI Runtime::worker_main(void* self) {
    auto* rt = static_cast<Runtime*>(self);
    try {
        rt->worker_loop();
    } catch (...) {
        log().write("worker stopped after an unexpected error; pass-through from now on");
    }
    // The slot falls back to the system DLL once nothing claims it.
    AcquireSRWLockExclusive(&rt->lock_);
    rt->pad_.connected = false;
    ReleaseSRWLockExclusive(&rt->lock_);
    return 0;
}

DWORD WINAPI Runtime::pipe_main(void* self) {
    serve_pipe(*static_cast<Runtime*>(self));
    return 0;
}

DWORD WINAPI Runtime::settings_pipe_main(void* self) {
    serve_settings_pipe(*static_cast<Runtime*>(self));
    return 0;
}

std::vector<std::string> Runtime::settings_request(const SettingsRequest& request) noexcept {
    try {
        if (request.error.empty() && request.verb == SettingsVerb::Reload)
            return reload_settings("reload over the pipe");
        if (request.error.empty() && request.verb == SettingsVerb::Save) {
            if (ini_path_.empty()) return {"error save the DLL's folder is unknown"};
            Config current;
            std::vector<IniValue> pack_values;
            {
                const SettingsLock held(settings_lock_, false);
                current = settings_;
                pack_values = pack_.ini_values();
            }
            const std::string before = read_text_file(ini_path_).value_or(std::string{});
            const std::string after = update_ini_text(before, current, pack_values);
            if (after != before && !replace_text_file(ini_path_, after)) {
                const DWORD error = GetLastError();
                log().write("save: cannot write ow2ds.ini (error %lu)", error);
                return {"error save cannot write ow2ds.ini (error " + std::to_string(error) + ")"};
            }
            ini_time_.store(file_write_time(ini_path_));
            {
                const SettingsLock held(settings_lock_, true);
                pack_.set_ini_text(after);
            }
            log().write("save: ow2ds.ini %s", after != before ? "written" : "already up to date");
            return {"ok save"};
        }
        Config before;
        Config after;
        SettingsOutcome out;
        {
            const SettingsLock held(settings_lock_, true);
            before = settings_;
            out = handle_settings_request(settings_, pack_, request);
            after = settings_;
        }
        if (out.changed) {
            settings_gen_.fetch_add(1, std::memory_order_release);
            log().write("setting changed over the pipe: %s",
                        describe_changes(changed_settings(before, after), after).c_str());
        }
        if (out.pack_changed && !out.replies.empty())
            log().write("game pack setting changed over the pipe: %s", out.replies.front().c_str());
        for (const std::string& line : out.replies)
            if (line.rfind("error ", 0) == 0 || line.rfind("ok define ", 0) == 0)
                log().write("pipe: %s", line.c_str());
        return std::move(out.replies);
    } catch (...) {
        return {"error internal"};
    }
}

std::vector<std::string> Runtime::reload_settings(const char* why) {
    const auto text = ini_path_.empty() ? std::nullopt : read_text_file(ini_path_);
    if (!text) {
        log().write("reload (%s): cannot read ow2ds.ini; settings unchanged", why);
        return {"error reload cannot read ow2ds.ini"};
    }
    ini_time_.store(file_write_time(ini_path_));
    const auto problems = validate_config_text(*text);
    for (std::size_t i = 0; i < problems.size() && i < kMaxLoggedProblems; ++i)
        log().write("ow2ds.ini line %d: %s", problems[i].line, problems[i].message.c_str());
    Config before;
    Config after;
    {
        const SettingsLock held(settings_lock_, true);
        before = settings_;
        settings_ = reloaded_config(settings_, *text);
        pack_.reload(*text);
        after = settings_;
    }
    const auto changed = changed_settings(before, after);
    if (!changed.empty()) settings_gen_.fetch_add(1, std::memory_order_release);
    log().write("ow2ds.ini reloaded (%s): %s", why,
                changed.empty() ? "nothing changed" : describe_changes(changed, after).c_str());
    return {"ok reload " + std::to_string(changed.size())};
}

void Runtime::watch_ini(double now) {
    if (ini_path_.empty() || now < next_ini_check_) return;
    next_ini_check_ = now + kIniCheckInterval;
    const std::uint64_t t = file_write_time(ini_path_);
    // A missing file (0) is not a change: the settings stay as they are.
    if (t == 0 || t == ini_time_.load()) return;
    reload_settings("the file changed");
}

bool Runtime::pick_up_settings(Device& device, double now) {
    const std::uint64_t gen = settings_gen_.load(std::memory_order_acquire);
    if (gen == settings_seen_) return false;
    settings_seen_ = gen;
    Config next;
    {
        const SettingsLock held(settings_lock_, false);
        next = settings_;
    }
    device.set_config(next, now);
    AcquireSRWLockExclusive(&lock_);
    pad_.touchpad_as_back = next.touchpad_as_back;
    const bool rumble_changed =
        rumble_enabled_ != next.rumble_enabled || rumble_scale_ != next.rumble_scale;
    rumble_enabled_ = next.rumble_enabled;
    rumble_scale_ = next.rumble_scale;
    // A rumble the game holds without calling again must follow the new
    // setting now, not at the game's next XInputSetState.
    if (rumble_changed) rumble_.rescale(game_rumble(last_vibration_));
    ReleaseSRWLockExclusive(&lock_);
    return true;
}

void Runtime::worker_loop() {
    Device device(start_config_);
    std::unique_ptr<HidTransport> transport;
    // Declared after transport so it runs first on any exit, including an
    // exception: the exit report must never name a handle already closed.
    struct ClearExitReport {
        Runtime* rt;
        ~ClearExitReport() { rt->clear_exit_report(); }
    } clear_on_exit{this};
    // After transport, so it is destroyed (and its thread stopped) before the
    // transport it writes through.
    std::unique_ptr<HapticsSender> haptics;
    ShotTracker shot(start_config_.haptics_shot_kick);
    std::unique_ptr<AudioCapture> capture;
    if (haptics_ != nullptr) {
        capture = AudioCapture::start(*haptics_, start_config_.haptics_source,
                                      [](const std::string& text) { log().write("%s", text.c_str()); });
        if (!capture) log().write("audio capture thread did not start; haptics carry rumble only");
    }
    double next_discovery = 0.0;
    bool first_attempt_done = false;

    PresenceNotifier notifier;
    RateLimit parse_failure_log(5, 60.0);
    bool first_report_logged = false;
    std::uint64_t failures_seen = 0;
    DeviceStats status_base;
    std::uint64_t status_calls_base = 0;
    double next_status = 0.0;

    for (;;) {
        double now = now_seconds();
        log_first_answers();

        if (transport && !device.connected()) {
            log_status(device.stats(), status_base, answers_for(true) - status_calls_base,
                       haptics_status());
            log().write("controller disconnected");
            haptics.reset();
            device.set_audio_haptics(false);
            clear_exit_report();
            publish(device);
            transport.reset();
            notifier.changed(now, answers_for(false));
        }

        if (!transport) {
            // Commands keep accumulating into the session while the pad is
            // away, and are replayed when it returns.
            drain(device, now);
            if (now >= next_discovery) {
                next_discovery = now + kDiscoveryInterval;
                transport = open_first_dualsense();
                if (transport) {
                    const HidDeviceInfo& info = transport->info();
                    device.attach(*transport, now);
                    log().write("controller connected: %s over %s (input %u, output %u bytes)",
                                pad_name(info.product_id), connection_name(info.connection),
                                info.input_length, info.output_length);
                    haptics = start_haptics(device, *transport);
                    // Only once a pad is here: with none, the DLL must stay a
                    // pass-through and not touch the game's sound engine.
                    // Starts once; later attaches do nothing.
                    start_bus_probe(start_config_);
                    prepare_exit_report(device, *transport);
                    publish(device);
                    first_report_logged = false;
                    status_base = device.stats();
                    status_calls_base = answers_for(true);
                    next_status = now + kStatusInterval;
                    // Only after publish(): the game must find the pad when it
                    // looks again.
                    notifier.changed(now, answers_for(true));
                }
                if (!first_attempt_done) {
                    first_attempt_done = true;
                    if (first_discovery_ != nullptr) SetEvent(first_discovery_);
                    // Once after start-up, in case the game looked before the
                    // DLL was ready.
                    if (!transport) notifier.changed(now, answers_for(false));
                }
            }
            if (!transport) {
                tick_notifier(notifier, false, now);
                Sleep(kIdleSleepMs);
                continue;
            }
        }

        int timeout = kReadTimeoutMs;
        for (int i = 0; i < kMaxReadsPerTick && device.connected(); ++i) {
            device.poll(timeout, &now_seconds);
            timeout = 0;
        }
        // The measured zone mapping of this pad, once per effect, so a play
        // session calibrates the raw fallback.
        for (const bool left : {true, false}) {
            if (const auto travel = device.take_travel(left))
                log().write("%s trigger travel: %s", left ? "left" : "right",
                            describe_travel(*travel).c_str());
        }
        // The method can also change here (the status stopped being believable).
        {
            const ActuationMethod now_l = device.left_method();
            const ActuationMethod now_r = device.right_method();
            if (now_l != logged_method_[0]) {
                log().write("left trigger actuation method now %s",
                            now_l == ActuationMethod::Status ? "status" : now_l == ActuationMethod::Raw ? "raw" : "none");
                logged_method_[0] = now_l;
            }
            if (now_r != logged_method_[1]) {
                log().write("right trigger actuation method now %s",
                            now_r == ActuationMethod::Status ? "status" : now_r == ActuationMethod::Raw ? "raw" : "none");
                logged_method_[1] = now_r;
            }
        }
        const DeviceStats& stats = device.stats();
        if (!first_report_logged && device.last_report()) {
            first_report_logged = true;
            log().write("first input report: %s", describe(*device.last_report()).c_str());
        }
        if (stats.parse_failures > failures_seen && device.last_failure()) {
            failures_seen = stats.parse_failures;
            std::uint64_t ignored = 0;
            if (parse_failure_log.allow(now, ignored)) {
                log().write("input report not parsed: %s (%llu not parsed in all)",
                            describe(*device.last_failure()).c_str(),
                            static_cast<unsigned long long>(failures_seen));
            }
        }
        if (!device.connected()) continue;

        now = now_seconds();
        if (drain(device, now)) prepare_exit_report(device, *transport);
        if (haptics_ != nullptr && haptics) publish_shot(device, shot);
        if (haptics_ != nullptr) {
            haptics_->set_rumble(device.effective_rumble(now));
            haptics_->paused.store(device.haptics_silenced(), std::memory_order_relaxed);
            haptics_->ui_ticks_allowed.store(device.ui_ticks_allowed(), std::memory_order_relaxed);
            haptics_->set_gain(device.haptics_gain_override().value_or(device.config().haptics_gain));
        }
        if (haptics && haptics->failed()) {
            log().write("haptics stream (%s) failed; classic rumble for this connection",
                        haptics->description().c_str());
            haptics.reset();
            device.set_audio_haptics(false);
        }
        device.update(now);
        publish(device);
        tick_notifier(notifier, true, now);

        if (now >= next_status) {
            const std::uint64_t calls = answers_for(true);
            log_status(device.stats(), status_base, calls - status_calls_base, haptics_status());
            log_latency();
            status_base = device.stats();
            status_calls_base = calls;
            next_status = now + kStatusInterval;
        }
    }
}

std::unique_ptr<HapticsSender> Runtime::start_haptics(Device& device, HidTransport& transport) {
    if (haptics_ == nullptr) return nullptr;
    std::string why;
    // The source allocates; without memory for it this connection keeps
    // classic rumble rather than ending the worker.
    std::unique_ptr<FrameSource> source;
    try {
        source = make_game_source(*haptics_);
    } catch (...) {
        log().write("audio haptics unavailable (out of memory); classic rumble for this connection");
        return nullptr;
    }
    std::unique_ptr<HapticsSender> sender =
        transport.connection() == Connection::Bluetooth
            ? start_bluetooth_sender(transport, std::move(source), *haptics_, why)
            : start_usb_sender(transport.info(), std::move(source), *haptics_, why);
    if (!sender) {
        log().write("audio haptics unavailable (%s); classic rumble for this connection",
                    why.c_str());
        return nullptr;
    }
    log().write("audio haptics started: %s", sender->description().c_str());
    device.set_audio_haptics(true);
    haptics_sent_base_ = haptics_->sent.load();
    haptics_failures_base_ = haptics_->write_failures.load();
    haptics_->underruns_signal.store(0);
    haptics_->underruns_silent.store(0);
    return sender;
}

void Runtime::publish_shot(const Device& device, ShotTracker& tracker) {
    // The fire trigger is R2.
    const TriggerProgram& p = device.program(false);
    ShotInputs in;
    in.presses = p.presses();
    in.releases = p.releases();
    in.pressed_at = p.pressed_at();
    in.released_at = p.released_at();
    in.firing = p.phase() == TriggerProgram::Phase::Firing;
    in.feel = p.feel();
    in.has_feel = p.has_feel();
    // Empty, reloading, rechambering and holstered arrive as an Off base,
    // under which the program never fires; these cover the rest.
    in.allowed = !device.haptics_paused() && device.ui_ticks_allowed();
    in.now = now_seconds();
    if (const auto train = tracker.update(in)) haptics_->shot.store(*train);
}

void Runtime::log_latency() {
    if (haptics_ == nullptr) return;
    const LatencyStat::Summary c = haptics_->capture_age.take();
    const LatencyStat::Summary r = haptics_->ring_wait.take();
    const LatencyStat::Summary b = haptics_->bus_age.take();
    const LatencyStat::Summary g = haptics_->rumble_delay.take();
    const LatencyStat::Summary k = haptics_->kick_delay.take();
    if (c.count + r.count + b.count + g.count + k.count == 0) return;
    log().write("latency ms (mean/max, count): capture %.1f/%.1f %llu, ring %.1f/%.1f %llu, "
                "bus levels %.1f/%.1f %llu, rumble request to report %.1f/%.1f %llu, "
                "fire press to report %.1f/%.1f %llu",
                c.mean_ms, c.max_ms, static_cast<unsigned long long>(c.count), r.mean_ms, r.max_ms,
                static_cast<unsigned long long>(r.count), b.mean_ms, b.max_ms,
                static_cast<unsigned long long>(b.count), g.mean_ms, g.max_ms,
                static_cast<unsigned long long>(g.count), k.mean_ms, k.max_ms,
                static_cast<unsigned long long>(k.count));
}

std::string Runtime::haptics_status() {
    if (haptics_ == nullptr) return {};
    const std::uint64_t sent = haptics_->sent.load();
    const std::uint64_t failures = haptics_->write_failures.load();
    const std::uint64_t open = haptics_->gate_open_frames.exchange(0);
    const std::uint64_t frames = haptics_->gate_frames.exchange(0);
    const std::uint64_t drive_open = haptics_->drive_open_frames.exchange(0);
    const std::uint64_t drive_frames = haptics_->drive_frames.exchange(0);
    const std::uint64_t ui_ticks = haptics_->ui_ticks.exchange(0);
    char drive[64] = "";
    if (drive_frames != 0)
        std::snprintf(drive, sizeof(drive), ", buses open %.0f%%, %llu ui ticks",
                      100.0 * static_cast<double>(drive_open) / static_cast<double>(drive_frames),
                      static_cast<unsigned long long>(ui_ticks));
    char text[360];
    std::snprintf(
        text, sizeof(text),
        "; haptics: %llu sent, underruns %llu with signal and %llu in silence, %llu write "
        "failures, peak %.3f, gate open %.0f%%%s, fatigue gain %.2f%s",
        static_cast<unsigned long long>(sent - haptics_sent_base_),
        static_cast<unsigned long long>(haptics_->underruns_signal.exchange(0)),
        static_cast<unsigned long long>(haptics_->underruns_silent.exchange(0)),
        static_cast<unsigned long long>(failures - haptics_failures_base_),
        static_cast<double>(haptics_->take_peak()),
        frames == 0 ? 0.0 : 100.0 * static_cast<double>(open) / static_cast<double>(frames), drive,
        static_cast<double>(HapticsShared::load_float(haptics_->fatigue_bits)),
        haptics_->paused.load() ? ", paused" : "");
    haptics_sent_base_ = sent;
    haptics_failures_base_ = failures;
    return text;
}

bool Runtime::drain(Device& device, double now) {
    watch_ini(now);
    const bool new_settings = pick_up_settings(device, now);
    AcquireSRWLockExclusive(&lock_);
    const std::vector<PipeEvent> events = pipe_events_.take();
    const std::optional<RumbleRequest> rumble = rumble_.take();
    ReleaseSRWLockExclusive(&lock_);

    const ActuationPoints left_before = device.left_points();
    const ActuationPoints right_before = device.right_points();
    const ActuationMethod left_method_before = device.left_method();
    const ActuationMethod right_method_before = device.right_method();
    for (const auto& e : events) {
        if (e) {
            device.apply(*e, now);
            if (const auto text = trigger_lines_.note(*e)) {
                std::uint64_t unlogged = 0;
                // A line that is not logged is forgotten, so that state is logged when
                // it next arrives instead of being taken as already known.
                if (!trigger_line_limit_.allow(now, unlogged)) trigger_lines_.forget();
                else {
                    if (unlogged > 0)
                        log().write("%s (%llu trigger lines before it not logged)", text->c_str(),
                                    static_cast<unsigned long long>(unlogged));
                    else
                        log().write("%s", text->c_str());
                }
            }
        } else {
            device.client_disconnected(now);
            trigger_lines_.forget();
            log().write("pipe client disconnected; triggers and light bar reset");
        }
    }
    if (rumble) device.set_rumble(rumble->rumble, rumble->time);
    // Once per effect change, so the log shows where the game is told the
    // trigger is pressed (calibration, docs/install.md).
    const auto method_name = [](ActuationMethod m) {
        return m == ActuationMethod::Status ? "status" : m == ActuationMethod::Raw ? "raw" : "none";
    };
    const auto log_points = [&](const char* side, const ActuationPoints& before,
                                const ActuationPoints& after, ActuationMethod method_before,
                                ActuationMethod method) {
        if (before == after && method_before == method) return;
        if (after.active)
            log().write("%s trigger actuation (%s): raw fallback presses at %d, releases below %d", side,
                        method_name(method), after.press, after.release);
        else
            log().write("%s trigger actuation: raw value passes through", side);
    };
    log_points("left", left_before, device.left_points(), left_method_before, device.left_method());
    log_points("right", right_before, device.right_points(), right_method_before,
               device.right_method());
    logged_method_[0] = device.left_method();
    logged_method_[1] = device.right_method();
    return new_settings || !events.empty();
}

void Runtime::publish(const Device& device) noexcept {
    AcquireSRWLockExclusive(&lock_);
    pad_.connected = device.connected();
    pad_.connection = device.connection();
    pad_.state = device.state();
    pad_.packet = device.packet();
    ReleaseSRWLockExclusive(&lock_);
}

void Runtime::prepare_exit_report(const Device& device, const HidTransport& transport) noexcept {
    try {
        const std::vector<std::uint8_t> report = device.final_report();
        if (report.empty()) return;
        const int next = exit_active_.load(std::memory_order_acquire) == 0 ? 1 : 0;
        ExitReport& slot = exit_reports_[next];
        slot.length = static_cast<DWORD>(transport.fit_output(report, slot.bytes, sizeof(slot.bytes)));
        exit_handle_.store(transport.handle(), std::memory_order_release);
        exit_active_.store(next, std::memory_order_release);
    } catch (...) {
    }
}

void Runtime::clear_exit_report() noexcept {
    exit_active_.store(-1, std::memory_order_release);
    exit_handle_.store(nullptr, std::memory_order_release);
}

// Runs inside DllMain on DLL_PROCESS_DETACH while the process terminates: the
// loader lock is held and every other thread is already gone, possibly in the
// middle of holding a heap or CRT lock. So this allocates nothing, takes no
// lock, logs nothing, creates nothing and joins nothing. It issues one
// overlapped write of bytes prepared earlier, on the handle the worker left
// open, signalling an event made at start-up, and waits a
// bounded time for the HID driver, which needs neither the loader lock nor
// any of our threads to complete it. The OVERLAPPED and buffer are members of
// a never-freed object, so a write still pending when the process is torn
// down never points into a dead stack frame.
void Runtime::write_exit_report() noexcept {
    const int active = exit_active_.load(std::memory_order_acquire);
    const HANDLE handle = exit_handle_.load(std::memory_order_acquire);
    if (active < 0 || handle == nullptr) return;
    const ExitReport& report = exit_reports_[active];
    if (report.length == 0) return;

    const HANDLE done = exit_event_;
    if (done == nullptr) return;
    ResetEvent(done);
    std::memset(&exit_ov_, 0, sizeof(exit_ov_));
    exit_ov_.hEvent = done;
    if (!WriteFile(handle, report.bytes, report.length, nullptr, &exit_ov_) &&
        GetLastError() != ERROR_IO_PENDING) {
        return;
    }
    if (WaitForSingleObject(done, kExitWriteTimeoutMs) == WAIT_OBJECT_0) return;
    CancelIoEx(handle, &exit_ov_);
    WaitForSingleObject(done, kExitWriteTimeoutMs);
}

}  // namespace ow2ds::win
