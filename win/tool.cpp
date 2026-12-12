// ow2ds_tool: checks the mod's pieces without the game. It drives the pad
// through the same transport and Device as the DLL.

#include "audio_capture.h"
#include "haptics.h"
#include "hid_transport.h"
#include "pipe_server.h"
#include "win_util.h"

#include "ow2ds/command.h"
#include "ow2ds/device.h"
#include "ow2ds/haptics_pattern.h"
#include "ow2ds/rate_limit.h"
#include "ow2ds/version.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>

using namespace ow2ds;
using namespace ow2ds::win;

namespace {

const char* connection_name(Connection c) { return c == Connection::Usb ? "USB" : "Bluetooth"; }

int usage() {
    std::fprintf(stderr,
                 "ow2ds_tool %s\n"
                 "usage:\n"
                 "  ow2ds_tool list             DualSense devices found\n"
                 "  ow2ds_tool monitor          print input changes and battery (Ctrl+C stops)\n"
                 "  ow2ds_tool send [--hold]    apply protocol lines from stdin to the pad\n"
                 "  ow2ds_tool pipe             send protocol lines from stdin to a running game\n"
                 "  ow2ds_tool haptics-test     play a 5 s pattern on the actuators: 60 Hz left,\n"
                 "                              right, both, then a 30-300 Hz sweep\n"
                 "  ow2ds_tool haptics-capture  capture the default output device for 10 s and\n"
                 "                              print the haptic level it would produce\n",
                 version());
    return 2;
}

int list() {
    const auto devices = enumerate_dualsenses();
    if (devices.empty()) {
        std::printf("no DualSense found\n");
        return 1;
    }
    for (const HidDeviceInfo& d : devices) {
        std::printf("%s  %s  input %u, output %u, feature %u bytes\n  %s\n",
                    d.product_id == kDualSenseEdgeProductId ? "DualSense Edge" : "DualSense",
                    connection_name(d.connection), d.input_length, d.output_length,
                    d.feature_length, narrow(d.path).c_str());
    }
    return 0;
}

std::unique_ptr<HidTransport> open_or_complain() {
    auto t = open_first_dualsense();
    if (!t) {
        std::fprintf(stderr, "no DualSense could be opened\n");
        return nullptr;
    }
    std::printf("opened %s over %s\n",
                t->info().product_id == kDualSenseEdgeProductId ? "DualSense Edge" : "DualSense",
                connection_name(t->connection()));
    return t;
}

void print_buttons(std::uint32_t b) {
    static const struct {
        std::uint32_t bit;
        const char* name;
    } kNames[] = {
        {kCross, "cross"},     {kCircle, "circle"},   {kSquare, "square"},
        {kTriangle, "triangle"}, {kL1, "L1"},          {kR1, "R1"},
        {kL2, "L2"},           {kR2, "R2"},           {kL3, "L3"},
        {kR3, "R3"},           {kCreate, "create"},   {kOptions, "options"},
        {kPs, "PS"},           {kTouchpad, "touchpad"}, {kMute, "mute"},
        {kDpadUp, "up"},       {kDpadDown, "down"},   {kDpadLeft, "left"},
        {kDpadRight, "right"},
    };
    for (const auto& n : kNames)
        if (b & n.bit) std::printf(" %s", n.name);
}

// Mirrors the DLL's worker: the same reads, the same writes (setup report,
// then the configured state), and the same parse diagnostics, so a pad that
// misbehaves in the game misbehaves here too.
int monitor() {
    auto transport = open_or_complain();
    if (!transport) return 1;
    Device device(load_config(module_dir(nullptr)));
    device.attach(*transport, now_seconds());
    int last_battery = -1;
    bool last_charging = false;
    bool first_report_shown = false;
    std::uint64_t failures_seen = 0;
    RateLimit failure_limit(5, 10.0);
    DeviceStats status_base;
    double next_status = now_seconds() + 10.0;
    while (device.connected()) {
        const bool changed = device.poll(20);
        device.update(now_seconds());
        const DeviceStats& stats = device.stats();
        if (!first_report_shown && device.last_report()) {
            first_report_shown = true;
            std::printf("first input report: %s\n", describe(*device.last_report()).c_str());
        }
        if (stats.parse_failures > failures_seen && device.last_failure()) {
            failures_seen = stats.parse_failures;
            std::uint64_t ignored = 0;
            if (failure_limit.allow(now_seconds(), ignored)) {
                std::printf("input report not parsed: %s (%llu not parsed in all)\n",
                            describe(*device.last_failure()).c_str(),
                            static_cast<unsigned long long>(failures_seen));
            }
        }
        if (now_seconds() >= next_status) {
            std::printf("status: %llu reports read, %llu not parsed, %llu writes, %llu write failures\n",
                        static_cast<unsigned long long>(stats.reports_read - status_base.reports_read),
                        static_cast<unsigned long long>(stats.parse_failures - status_base.parse_failures),
                        static_cast<unsigned long long>(stats.writes - status_base.writes),
                        static_cast<unsigned long long>(stats.write_failures - status_base.write_failures));
            status_base = stats;
            next_status = now_seconds() + 10.0;
        }
        if (changed) {
            const ControllerState& s = device.state();
            std::printf("#%u  L(%3u,%3u) R(%3u,%3u) L2 %3u R2 %3u ", device.packet(), s.left_x,
                        s.left_y, s.right_x, s.right_y, s.l2, s.r2);
            print_buttons(s.buttons);
            std::printf("\n");
            if (s.battery_percent != last_battery || s.charging != last_charging) {
                last_battery = s.battery_percent;
                last_charging = s.charging;
                std::printf("battery about %u%%%s\n", s.battery_percent,
                            s.charging ? ", charging" : "");
            }
        }
        std::fflush(stdout);
    }
    std::printf("controller disconnected\n");
    return 1;
}

// Keeps reading input (so a Bluetooth pad stays in full-report mode) and
// writing output for `seconds`.
void pump(Device& device, double seconds) {
    const double end = now_seconds() + seconds;
    while (device.connected() && now_seconds() < end) {
        device.poll(4);
        device.update(now_seconds());
    }
}

int send(bool hold) {
    auto transport = open_or_complain();
    if (!transport) return 1;
    Device device(load_config(module_dir(nullptr)));
    device.attach(*transport, now_seconds());
    pump(device, 0.05);

    std::string line;
    while (device.connected() && std::getline(std::cin, line)) {
        const auto command = parse_command(line);
        if (!command) {
            std::fprintf(stderr, "rejected: %s\n", line.c_str());
            continue;
        }
        device.apply(*command, now_seconds());
        pump(device, 0.05);
        std::printf("applied: %s\n", line.c_str());
    }
    // Long enough for the last change to clear the write interval.
    pump(device, 0.1);
    if (hold) {
        std::printf("holding; Ctrl+C stops\n");
        std::fflush(stdout);
        while (device.connected()) pump(device, 1.0);
    } else {
        std::printf("done; the pad keeps the last state until something else writes to it "
                    "(echo reset | ow2ds_tool send)\n");
    }
    if (!device.connected()) {
        std::fprintf(stderr, "controller disconnected\n");
        return 1;
    }
    return 0;
}

int pipe() {
    HANDLE p = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 2 && p == INVALID_HANDLE_VALUE; ++attempt) {
        p = CreateFileW(kPipeName, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (p == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PIPE_BUSY) {
            WaitNamedPipeW(kPipeName, 2000);
        } else if (p == INVALID_HANDLE_VALUE) {
            break;
        }
    }
    if (p == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND) {
            std::fprintf(stderr, "no pipe: is the game running with the mod loaded?\n");
        } else if (error == ERROR_PIPE_BUSY) {
            std::fprintf(stderr, "the pipe is busy: another client is connected\n");
        } else {
            std::fprintf(stderr, "cannot open the pipe (error %lu)\n", error);
        }
        return 1;
    }
    std::string line;
    int status = 0;
    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!parse_command(line)) std::fprintf(stderr, "warning: the mod will reject: %s\n", line.c_str());
        line.push_back('\n');
        DWORD written = 0;
        if (!WriteFile(p, line.data(), static_cast<DWORD>(line.size()), &written, nullptr) ||
            written != line.size()) {
            std::fprintf(stderr, "pipe write failed (error %lu)\n", GetLastError());
            status = 1;
            break;
        }
    }
    CloseHandle(p);
    return status;
}

}  // namespace

// Runs the pattern through the same sender the DLL uses, with the state
// report's emulated-rumble flags cleared the same way.
int haptics_test() {
    auto transport = open_or_complain();
    if (!transport) return 1;
    const Config config = load_config(module_dir(nullptr));
    HapticsShared shared(config);
    Device device(config);
    device.attach(*transport, now_seconds());

    std::string why;
    std::unique_ptr<HapticsSender> sender =
        transport->connection() == Connection::Bluetooth
            ? start_bluetooth_sender(*transport, make_pattern_source(), shared, why)
            : start_usb_sender(transport->info(), make_pattern_source(), shared, why);
    if (!sender) {
        std::fprintf(stderr, "haptics did not start: %s\n", why.c_str());
        return 1;
    }
    device.set_audio_haptics(true);
    std::printf("playing through %s: 60 Hz left, right, both, then a 30-300 Hz sweep\n",
                sender->description().c_str());
    std::fflush(stdout);

    const double end = now_seconds() + kHapticsTestSeconds + 0.3;
    while (now_seconds() < end && device.connected() && !sender->failed()) {
        device.poll(4);
        device.update(now_seconds());
    }
    const bool failed = sender->failed();
    sender.reset();
    device.set_audio_haptics(false);
    const double settle = now_seconds() + 0.1;
    while (now_seconds() < settle && device.connected()) {
        device.poll(4);
        device.update(now_seconds());
    }
    std::printf("sent %llu %s, %llu write failures, peak level %.2f%s\n",
                static_cast<unsigned long long>(shared.sent.load()),
                transport->connection() == Connection::Bluetooth ? "reports" : "audio buffers",
                static_cast<unsigned long long>(shared.write_failures.load()),
                static_cast<double>(shared.take_peak()), failed ? "; the stream gave up" : "");
    return failed || !device.connected() ? 1 : 0;
}

// The capture half on its own: what the default output device would make the
// actuators do.
int haptics_capture() {
    Config config = load_config(module_dir(nullptr));
    HapticsShared shared(config);
    auto capture = AudioCapture::start(shared, HapticsSource::Endpoint, [](const std::string& text) {
        std::printf("%s\n", text.c_str());
        std::fflush(stdout);
    });
    if (!capture) {
        std::fprintf(stderr, "the capture thread did not start\n");
        return 1;
    }
    std::vector<StereoFrame> frames;
    for (int tick = 0; tick < 20; ++tick) {
        Sleep(500);
        frames.assign(shared.ring.available(), StereoFrame{});
        shared.ring.read(frames);
        float left = 0.0f, right = 0.0f;
        for (const StereoFrame& f : frames) {
            left = std::max(left, std::fabs(f.left));
            right = std::max(right, std::fabs(f.right));
        }
        std::printf("%5.1f s  %4zu frames  left %.3f  right %.3f%s\n", (tick + 1) * 0.5,
                    frames.size(), static_cast<double>(left), static_cast<double>(right),
                    shared.capture_running ? "" : "  (not capturing)");
        std::fflush(stdout);
    }
    return 0;
}

int main(int argc, char** argv) {
    try {
        if (argc < 2) return usage();
        const std::string cmd = argv[1];
        if (cmd == "list" && argc == 2) return list();
        if (cmd == "monitor" && argc == 2) return monitor();
        if (cmd == "send" && argc == 2) return send(false);
        if (cmd == "send" && argc == 3 && std::strcmp(argv[2], "--hold") == 0) return send(true);
        if (cmd == "pipe" && argc == 2) return pipe();
        if (cmd == "haptics-test" && argc == 2) return haptics_test();
        if (cmd == "haptics-capture" && argc == 2) return haptics_capture();
        return usage();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
