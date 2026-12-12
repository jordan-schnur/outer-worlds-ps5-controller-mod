#include "runtime.h"

#include "audio_capture.h"
#include "bus_probe.h"
#include "haptics.h"
#include "hid_transport.h"
#include "log.h"
#include "pipe_server.h"
#include "win_util.h"

#include "ow2ds/device.h"
#include "ow2ds/rate_limit.h"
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

}  // namespace

Runtime::Runtime(const Config& config) : config_(config) { InitializeSRWLock(&lock_); }

Runtime* Runtime::start(const Config& config) noexcept {
    // The copies below allocate (the probe's bus list), so a failure must
    // not escape this noexcept function.
    Runtime* rt = nullptr;
    try {
        rt = new Runtime(config);
    } catch (...) {
        return nullptr;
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
    return rt;
}

bool Runtime::wait_first_discovery(DWORD timeout_ms) noexcept {
    if (first_discovery_ == nullptr) return false;
    return WaitForSingleObject(first_discovery_, timeout_ms) == WAIT_OBJECT_0;
}

void Runtime::note_get_state(DWORD user_index, bool ex, bool dualsense, DWORD result) noexcept {
    if (dualsense && result == ERROR_SUCCESS) {
        answered_present_.fetch_add(1, std::memory_order_relaxed);
    } else if (!dualsense && user_index == dualsense_slot(config_.slot)) {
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
    // mode = off: the game's rumble goes nowhere.
    const Rumble r = config_.haptics_mode == HapticsMode::Off ? Rumble{0, 0}
                                                              : to_rumble(vibration, config_);
    const double now = now_seconds();
    AcquireSRWLockExclusive(&lock_);
    rumble_.request(r, now);
    ReleaseSRWLockExclusive(&lock_);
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

void Runtime::worker_loop() {
    Device device(config_);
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
    std::unique_ptr<AudioCapture> capture;
    if (haptics_ != nullptr) {
        capture = AudioCapture::start(*haptics_, config_.haptics_source,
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
                    start_bus_probe(config_);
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
            device.poll(timeout, now_seconds());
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
        if (haptics_ != nullptr) {
            haptics_->set_rumble(device.effective_rumble(now));
            haptics_->paused.store(device.haptics_paused(), std::memory_order_relaxed);
            haptics_->set_gain(device.haptics_gain_override().value_or(config_.haptics_gain));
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
            status_base = device.stats();
            status_calls_base = calls;
            next_status = now + kStatusInterval;
        }
    }
}

std::unique_ptr<HapticsSender> Runtime::start_haptics(Device& device, HidTransport& transport) {
    if (haptics_ == nullptr) return nullptr;
    std::string why;
    std::unique_ptr<HapticsSender> sender =
        transport.connection() == Connection::Bluetooth
            ? start_bluetooth_sender(transport, make_game_source(*haptics_), *haptics_, why)
            : start_usb_sender(transport.info(), make_game_source(*haptics_), *haptics_, why);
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

std::string Runtime::haptics_status() {
    if (haptics_ == nullptr) return {};
    const std::uint64_t sent = haptics_->sent.load();
    const std::uint64_t failures = haptics_->write_failures.load();
    const std::uint64_t open = haptics_->gate_open_frames.exchange(0);
    const std::uint64_t frames = haptics_->gate_frames.exchange(0);
    char text[320];
    std::snprintf(
        text, sizeof(text),
        "; haptics: %llu sent, underruns %llu with signal and %llu in silence, %llu write "
        "failures, peak %.3f, gate open %.0f%%, fatigue gain %.2f%s",
        static_cast<unsigned long long>(sent - haptics_sent_base_),
        static_cast<unsigned long long>(haptics_->underruns_signal.exchange(0)),
        static_cast<unsigned long long>(haptics_->underruns_silent.exchange(0)),
        static_cast<unsigned long long>(failures - haptics_failures_base_),
        static_cast<double>(haptics_->take_peak()),
        frames == 0 ? 0.0 : 100.0 * static_cast<double>(open) / static_cast<double>(frames),
        static_cast<double>(HapticsShared::load_float(haptics_->fatigue_bits)),
        haptics_->paused.load() ? ", paused" : "");
    haptics_sent_base_ = sent;
    haptics_failures_base_ = failures;
    return text;
}

bool Runtime::drain(Device& device, double now) {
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
            if (const auto* f = std::get_if<TriggerFeelCommand>(&*e)) {
                const char* side = f->side == TriggerSide::Left    ? "left"
                                   : f->side == TriggerSide::Right ? "right"
                                                                   : "both";
                log().write("%s trigger feel: %s", side,
                            f->spec ? describe_feel(*f->spec).c_str() : "off");
            }
        } else {
            device.client_disconnected(now);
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
    return !events.empty();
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
