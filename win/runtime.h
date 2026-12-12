#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "ow2ds/command.h"
#include "ow2ds/actuation.h"
#include "ow2ds/config.h"
#include "ow2ds/controller_state.h"
#include "ow2ds/pipe_events.h"
#include "ow2ds/presence_notifier.h"
#include "ow2ds/rumble_requests.h"
#include "ow2ds/xinput_map.h"

#include <atomic>
#include <memory>
#include <string>
#include <cstdint>
#include <optional>
#include <vector>

namespace ow2ds {
class Device;
}

namespace ow2ds::win {

class HidTransport;
struct HapticsShared;
class HapticsSender;

struct PadSnapshot {
    bool connected = false;
    Connection connection = Connection::Usb;
    ControllerState state;
    std::uint32_t packet = 0;
    // False after XInputEnable(FALSE): the slot then reads as a neutral pad.
    bool xinput_enabled = true;
};

// The mod's state inside the game process. XInput calls, the pipe thread and
// the worker thread meet here, and only ever hold the lock to copy a few
// fields: all device I/O happens on the worker thread, outside the lock.
//
// Created once and never destroyed: the DLL pins itself in memory before
// starting the threads, so this lives until the process ends.
class Runtime {
public:
    // Starts the worker and pipe threads. nullptr if either cannot start.
    static Runtime* start(const Config& config) noexcept;

    const Config& config() const noexcept { return config_; }

    // Called from game threads. Never block on the device.
    PadSnapshot snapshot() const noexcept;
    void set_rumble(const XInputVibration& vibration) noexcept;
    void set_xinput_enabled(bool enabled) noexcept;

    // Waits at most timeout_ms for the worker's first discovery attempt, so
    // the game's first XInput call already sees a pad that is present. The
    // wait is on an event, never on device I/O from this thread.
    // True when the attempt finished in time.
    bool wait_first_discovery(DWORD timeout_ms) noexcept;

    // Records how an XInputGetState (ex: ordinal 100) call was answered.
    // Lock-free; the worker does the logging.
    void note_get_state(DWORD user_index, bool ex, bool dualsense, DWORD result) noexcept;

    // Called from the pipe thread.
    void post_command(const Command& command) noexcept;
    void post_client_gone() noexcept;

    // Called from DllMain at process exit: one write of the last prepared
    // final report on the still-open handle, bounded in time.
    void write_exit_report() noexcept;

private:
    explicit Runtime(const Config& config) noexcept;

    static DWORD WINAPI worker_main(void* self);
    static DWORD WINAPI pipe_main(void* self);
    void worker_loop();
    // Applies what game threads and the pipe left. True when any command ran.
    bool drain(Device& device, double now);
    void publish(const Device& device) noexcept;
    void prepare_exit_report(const Device& device, const HidTransport& transport) noexcept;
    void clear_exit_report() noexcept;
    std::uint64_t answers_for(bool present) const noexcept;
    void tick_notifier(PresenceNotifier& notifier, bool present, double now);
    void log_first_answers();
    // Starts the audio haptics stream for a new connection, if the mode asks
    // for it; on success the state report stops asserting emulated rumble.
    std::unique_ptr<HapticsSender> start_haptics(Device& device, HidTransport& transport);
    std::string haptics_status();

    Config config_;

    mutable SRWLOCK lock_;
    // Guarded by lock_.
    PadSnapshot pad_;
    RumbleRequests rumble_;
    PipeEventQueue pipe_events_;

    // Double-buffered so the process-exit write never sees a half-written
    // report, even if the worker was killed mid-copy.
    struct ExitReport {
        std::uint8_t bytes[1024];
        DWORD length;
    };
    ExitReport exit_reports_[2]{};
    std::atomic<int> exit_active_{-1};
    std::atomic<HANDLE> exit_handle_{nullptr};
    OVERLAPPED exit_ov_{};
    // Created up front so the exit path makes no new kernel objects.
    HANDLE exit_event_ = nullptr;

    // Signalled after the worker's first discovery attempt.
    HANDLE first_discovery_ = nullptr;
    // XInputGetState answers given as the DualSense (successful), and given
    // for the DualSense's index while it is away. The notifier stops once the
    // game has asked again under the new presence.
    std::atomic<std::uint64_t> answered_present_{0};
    std::atomic<std::uint64_t> answered_absent_{0};
    // First answer per user index, [index][ex]; 0 means none yet. Written once
    // by game threads, logged by the worker.
    std::atomic<std::uint64_t> first_answer_[4][2]{};
    bool first_answer_logged_[4][2]{};

    // Audio haptics; null unless [haptics] mode = audio. Created before the
    // threads start and never freed.
    HapticsShared* haptics_ = nullptr;
    // Worker only: the actuation method last written to the log, [left, right].
    ActuationMethod logged_method_[2]{};
    // Worker only: bases for the status line's differences.
    std::uint64_t haptics_sent_base_ = 0;
    std::uint64_t haptics_failures_base_ = 0;
};

}  // namespace ow2ds::win
