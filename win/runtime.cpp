#include "runtime.h"

#include "hid_transport.h"
#include "log.h"
#include "pipe_server.h"
#include "win_util.h"

#include "ow2ds/device.h"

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
// A pipe client that floods faster than the worker drains loses lines rather
// than growing memory without bound.
constexpr std::size_t kMaxPipeEvents = 1024;
// Bounded so the game's exit is never held up by a pad that stopped
// answering.
constexpr DWORD kExitWriteTimeoutMs = 50;

const char* connection_name(Connection c) { return c == Connection::Usb ? "USB" : "Bluetooth"; }

const char* pad_name(USHORT product_id) {
    return product_id == kDualSenseEdgeProductId ? "DualSense Edge" : "DualSense";
}

}  // namespace

Runtime::Runtime(const Config& config) noexcept : config_(config) { InitializeSRWLock(&lock_); }

Runtime* Runtime::start(const Config& config) noexcept {
    auto* rt = new (std::nothrow) Runtime(config);
    if (rt == nullptr) return nullptr;
    rt->exit_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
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

PadSnapshot Runtime::snapshot() const noexcept {
    AcquireSRWLockShared(&lock_);
    PadSnapshot s = pad_;
    ReleaseSRWLockShared(&lock_);
    return s;
}

void Runtime::set_rumble(const XInputVibration& vibration) noexcept {
    const Rumble r = to_rumble(vibration, config_);
    const double now = now_seconds();
    AcquireSRWLockExclusive(&lock_);
    // XInputEnable(FALSE) silences rumble until the game enables it again.
    if (pad_.xinput_enabled) {
        rumble_ = r;
        rumble_time_ = now;
        rumble_fresh_ = true;
    }
    ReleaseSRWLockExclusive(&lock_);
}

void Runtime::set_xinput_enabled(bool enabled) noexcept {
    const double now = now_seconds();
    AcquireSRWLockExclusive(&lock_);
    pad_.xinput_enabled = enabled;
    if (!enabled) {
        rumble_ = Rumble{0, 0};
        rumble_time_ = now;
        rumble_fresh_ = true;
    }
    ReleaseSRWLockExclusive(&lock_);
}

void Runtime::post_command(const Command& command) noexcept {
    AcquireSRWLockExclusive(&lock_);
    try {
        if (pipe_events_.size() < kMaxPipeEvents) pipe_events_.emplace_back(command);
    } catch (...) {
        // Out of memory: the line is lost, the game is not.
    }
    ReleaseSRWLockExclusive(&lock_);
}

void Runtime::post_client_gone() noexcept {
    AcquireSRWLockExclusive(&lock_);
    try {
        // Always kept, even over the cap, so a reset is never lost.
        pipe_events_.emplace_back(std::nullopt);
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
    double next_discovery = 0.0;

    for (;;) {
        double now = now_seconds();

        if (transport && !device.connected()) {
            log().write("controller disconnected");
            clear_exit_report();
            publish(device);
            transport.reset();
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
                    prepare_exit_report(device, *transport);
                    publish(device);
                }
            }
            if (!transport) {
                Sleep(kIdleSleepMs);
                continue;
            }
        }

        int timeout = kReadTimeoutMs;
        for (int i = 0; i < kMaxReadsPerTick && device.connected(); ++i) {
            device.poll(timeout);
            timeout = 0;
        }
        if (!device.connected()) continue;

        now = now_seconds();
        if (drain(device, now)) prepare_exit_report(device, *transport);
        device.update(now);
        publish(device);
    }
}

bool Runtime::drain(Device& device, double now) {
    std::vector<std::optional<Command>> events;
    bool fresh = false;
    Rumble rumble{0, 0};
    double rumble_time = 0.0;

    AcquireSRWLockExclusive(&lock_);
    events.swap(pipe_events_);
    fresh = rumble_fresh_;
    rumble = rumble_;
    rumble_time = rumble_time_;
    rumble_fresh_ = false;
    ReleaseSRWLockExclusive(&lock_);

    for (const auto& e : events) {
        if (e) {
            device.apply(*e, now);
        } else {
            device.client_disconnected(now);
            log().write("pipe client disconnected; triggers and light bar reset");
        }
    }
    if (fresh) device.set_rumble(rumble, rumble_time);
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
