#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "ow2ds/command.h"
#include "ow2ds/config.h"
#include "ow2ds/controller_state.h"
#include "ow2ds/xinput_map.h"

#include <atomic>
#include <cstdint>
#include <optional>
#include <vector>

namespace ow2ds {
class Device;
}

namespace ow2ds::win {

class HidTransport;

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

    Config config_;

    mutable SRWLOCK lock_;
    // Guarded by lock_.
    PadSnapshot pad_;
    Rumble rumble_{0, 0};
    double rumble_time_ = 0.0;
    bool rumble_fresh_ = false;
    // nullopt marks a client disconnect, kept in order with the commands.
    std::vector<std::optional<Command>> pipe_events_;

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
};

}  // namespace ow2ds::win
