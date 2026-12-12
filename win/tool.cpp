// ow2ds_tool: checks the mod's pieces without the game. It drives the pad
// through the same transport and Device as the DLL.

#include "audio_capture.h"
#include "haptics.h"
#include "hid_transport.h"
#include "pipe_server.h"
#include "tool_config.h"
#include "win_util.h"

#include "ow2ds/command.h"
#include "ow2ds/device.h"
#include "ow2ds/game_mix.h"
#include "ow2ds/haptics_gate.h"
#include "ow2ds/haptics_pattern.h"
#include "ow2ds/wav.h"
#include "ow2ds/rate_limit.h"
#include "ow2ds/version.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <cstring>
#include <iostream>
#include <string>
#include <string_view>
#include <variant>

using namespace ow2ds;
using namespace ow2ds::win;

namespace {

const char* connection_name(Connection c) { return c == Connection::Usb ? "USB" : "Bluetooth"; }

// "0x27 status 2 zone 7": the pad's own report of where the trigger is. 0x09
// is what it sends with no effect applied.
std::string describe_trigger_status(std::uint8_t byte) {
    char text[40];
    std::snprintf(text, sizeof(text), "0x%02X st %u zone %u", byte, trigger_status(byte),
                  trigger_zone(byte));
    return text;
}

int usage() {
    std::fprintf(stderr,
                 "ow2ds_tool %s\n"
                 "usage:\n"
                 "  ow2ds_tool list             DualSense devices found\n"
                 "  ow2ds_tool config menu      change the settings in a full-screen menu (live\n"
                 "                              while the game runs); also config list, get, set\n"
                 "  ow2ds_tool monitor          print input changes and battery (Ctrl+C stops)\n"
                 "  ow2ds_tool send [--hold]    apply protocol lines from stdin to the pad\n"
                 "  ow2ds_tool pipe             send protocol lines from stdin to a running game\n"
                 "  ow2ds_tool trigger-cal [left|right] <effect>\n"
                 "                              apply a trigger effect (as on the pipe, for\n"
                 "                              example: trigger-cal right weapon 4 6 4) and\n"
                 "                              print the raw trigger live with the press and\n"
                 "                              release points marked (Ctrl+C stops)\n"
                 "  ow2ds_tool trigger-feel <mode> <interval_ms> [burst_count [charge_ms\n"
                 "                              [amp freq kick_ms strength start end]]]\n"
                 "                              [--base <effect>]\n"
                 "                              run the trigger program on the right trigger as\n"
                 "                              the game would (mode: semiautomatic, automatic,\n"
                 "                              burst, charge, burstcharge, melee; 0 = unknown;\n"
                 "                              tools/trigger-feel.py line prints the numbers for\n"
                 "                              a weapon's stats) over the base effect (default\n"
                 "                              weapon 4 6 4, or feedback 4 2 for melee) and print\n"
                 "                              each effect it applies (Ctrl+C stops)\n"
                 "  ow2ds_tool shot-kick <trigger-feel arguments> [--base <effect>] [--gain x]\n"
                 "                              [--floor x] [--min-hz x] [--duck-db x] [--duck-ms x]\n"
                 "                              [--rumble-duck-db x] [--strength x] [--compare]\n"
                 "                              [--audio-delay ms] [--audio-level x] [--audio-ms ms]\n"
                 "                              [--audio-hz x] [--rumble-delay ms]\n"
                 "                              [--rumble-level x] [--rumble-ms ms]\n"
                 "                              rehearse [haptics] shot_kick with no game: each\n"
                 "                              pull of the right trigger plays the kick as the\n"
                 "                              DLL would, then a made-up late shot sound (and\n"
                 "                              rumble, with --rumble-level) through the same\n"
                 "                              mix and duck; options override ow2ds.ini for the\n"
                 "                              run and the numbers used are printed; --compare\n"
                 "                              takes turns: sound alone, kick + sound, kick\n"
                 "                              with the sound ducked\n"
                 "  ow2ds_tool haptics-test     play a 5 s pattern on the actuators: 60 Hz left,\n"
                 "                              right, both, then a 30-300 Hz sweep\n"
                 "  ow2ds_tool haptics-capture [seconds]\n"
                 "                              capture the default output device (60 s by\n"
                 "                              default) and print, per second, the level\n"
                 "                              before and after the gate\n"
                 "  ow2ds_tool haptics-file <file.wav>\n"
                 "                              run a recording through the whole chain to\n"
                 "                              the pad, printing the gate per second first\n",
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
            const ControllerState& s = device.raw_state();
            std::printf("#%u  L(%3u,%3u) R(%3u,%3u) L2 %3u [%s] R2 %3u [%s] ", device.packet(),
                        s.left_x, s.left_y, s.right_x, s.right_y, s.l2,
                        describe_trigger_status(s.l2_status).c_str(), s.r2,
                        describe_trigger_status(s.r2_status).c_str());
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
        const double now = now_seconds();
        device.poll(4, now);
        device.update(now);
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

std::atomic<bool> g_stop{false};

BOOL WINAPI on_ctrl(DWORD) {
    g_stop.store(true);
    return TRUE;  // handled: the tool releases the trigger before it exits
}

// `trigger-cal [left|right] <effect args>`: the IC pulls slowly, notes the raw
// value where the click lets go, and compares it with the marked points.
int trigger_cal(int argc, char** argv) {
    int i = 2;
    std::string side = "right";
    if (i < argc && (std::strcmp(argv[i], "left") == 0 || std::strcmp(argv[i], "right") == 0))
        side = argv[i++];
    std::string line = "trigger " + side;
    for (; i < argc; ++i) line += std::string(" ") + argv[i];
    const auto command = parse_command(line);
    if (!command) {
        std::fprintf(stderr, "rejected: %s\n", line.c_str());
        return 2;
    }
    auto transport = open_or_complain();
    if (!transport) return 1;
    SetConsoleCtrlHandler(on_ctrl, TRUE);
    Device device(load_config(module_dir(nullptr)));
    device.attach(*transport, now_seconds());
    pump(device, 0.05);
    device.apply(*command, now_seconds());
    pump(device, 0.05);

    const bool left = side == "left";
    const ActuationPoints pts = left ? device.left_points() : device.right_points();
    if (pts.active)
        std::printf("%s: press at raw %d, release below raw %d. Pull slowly and note the raw value\n"
                    "where the click lets go.\n",
                    line.c_str(), pts.press, pts.release);
    else
        std::printf("%s: this effect has no break, so the raw value passes through.\n", line.c_str());
    std::fflush(stdout);

    int shown = -1000;
    int shown_status = -1;
    while (device.connected() && !g_stop.load()) {
        device.poll(4);
        device.update(now_seconds());
        const ControllerState& raw = device.raw_state();
        const ControllerState& game = device.state();
        const int value = left ? raw.l2 : raw.r2;
        const int reported = left ? game.l2 : game.r2;
        const std::uint8_t status = left ? raw.l2_status : raw.r2_status;
        // One line per few units, or per change of what the pad reports, so a
        // slow pull stays readable and every status step shows.
        if (std::abs(value - shown) < 3 && status == shown_status && !(value == 0 && shown != 0))
            continue;
        shown = value;
        shown_status = status;
        const char* mark = "";
        if (pts.active) mark = value >= pts.press ? " <= press point reached"
                              : value < pts.release ? " (below release point)" : "";
        std::printf("raw %3d  pad %s  game sees %3d%s\n", value,
                    describe_trigger_status(status).c_str(), reported, mark);
        std::fflush(stdout);
    }
    const TravelSummary& travel = device.travel(left);
    std::printf("\nsummary of %d reports under this effect: ", travel.samples);
    const std::string seen = describe_travel(travel);
    std::printf("%s\n", seen.empty() ? "nothing seen (was the trigger pulled?)" : seen.c_str());
    if (!seen.empty())
        std::printf("Read it as: a zone starts at the lowest raw value listed for it. Compare with\n"
                    "zone_width/zone_offset in ow2ds.ini (raw = offset + zone * width), and tell us\n"
                    "the numbers if they differ.\n");
    std::printf("releasing the trigger\n");
    device.apply(ResetCommand{}, now_seconds());
    pump(device, 0.2);
    device.shutdown();
    return device.connected() ? 1 : 0;
}

// `trigger-feel <triggerfeel arguments> [--base <effect>]`: a base effect (a
// mid click, or a light held resistance for melee, unless --base names one)
// plus the triggerfeel line a game pack would send, on the real pad, so a
// shape and a weapon's numbers can be felt without any game.
int trigger_feel(int argc, char** argv) {
    std::string feel_line = "triggerfeel right";
    std::string base_args;
    int i = 2;
    for (; i < argc && std::string_view(argv[i]) != "--base"; ++i) feel_line += std::string(" ") + argv[i];
    for (++i; i < argc; ++i) base_args += std::string(" ") + argv[i];
    const auto feel = parse_command(feel_line);
    const auto* spec = feel ? std::get_if<TriggerFeelCommand>(&*feel) : nullptr;
    if (spec == nullptr || !spec->spec) {
        std::fprintf(stderr, "rejected: %s\n", feel_line.c_str());
        return 2;
    }
    if (base_args.empty())
        base_args = spec->spec->mode == FeelMode::Melee ? " feedback 4 2" : " weapon 4 6 4";
    const std::string base_line = "trigger right" + base_args;
    const auto base = parse_command(base_line);
    if (!base || !std::holds_alternative<TriggerCommand>(*base)) {
        std::fprintf(stderr, "rejected: %s\n", base_line.c_str());
        return 2;
    }
    auto transport = open_or_complain();
    if (!transport) return 1;
    SetConsoleCtrlHandler(on_ctrl, TRUE);
    const Config config = load_config(module_dir(nullptr));
    Device device(config);
    device.attach(*transport, now_seconds());
    pump(device, 0.05);
    device.apply(*base, now_seconds());
    device.apply(*feel, now_seconds());
    pump(device, 0.05);
    std::printf("%s + %s (strength scale %.2f, feel scale %.2f%s). Pull the right trigger; each\n"
                "change of the effect on it is printed with the time since the press.\n",
                base_line.c_str(), feel_line.c_str(), static_cast<double>(config.trigger_strength_scale),
                static_cast<double>(config.trigger_feel_scale),
                config.trigger_feel ? "" : "; [triggers] feel = no in ow2ds.ini: the base only");
    std::fflush(stdout);

    std::string shown;
    bool was_down = false;
    double pressed_at = now_seconds();
    while (device.connected() && !g_stop.load()) {
        device.poll(4, &now_seconds);
        const double now = now_seconds();
        device.update(now);
        const bool down = device.state().r2 > 0;
        if (down && !was_down) {
            pressed_at = now;
            std::printf("-- pressed (raw %d)\n", device.raw_state().r2);
        } else if (!down && was_down) {
            std::printf("-- released after %.0f ms (raw %d)\n", (now - pressed_at) * 1000.0,
                        device.raw_state().r2);
        }
        was_down = down;
        const std::string effect = describe_trigger(device.trigger_output(false, now));
        if (effect != shown) {
            std::printf("%+7.0f ms  raw %3d  game %3d  trigger: %s\n", (now - pressed_at) * 1000.0,
                        device.raw_state().r2, device.state().r2, effect.c_str());
            shown = effect;
        }
        std::fflush(stdout);
    }
    std::printf("releasing the trigger\n");
    device.apply(ResetCommand{}, now_seconds());
    pump(device, 0.2);
    device.shutdown();
    return device.connected() ? 1 : 0;
}

// The first kick's largest sample at the actuators' rate: the decay starts
// at once, so a slow kick peaks well under its amplitude.
float kick_peak(const ShotTrain& t) {
    ShotTrain one = t;
    one.start = 0.0;
    float p = 0.0f;
    for (double s = 0.0; s * 1000.0 < one.length_ms; s += 1.0 / kHapticsRate)
        p = std::max(p, std::fabs(shot_kick_sample(one, s)));
    return p;
}

// What the audio path makes of a sound of peak `level` in the ring: the
// strength, the ceiling, then a duck of `duck` (1 for none). Leaves out the
// gate's onset shaping and fatigue, so it is an upper bound.
float felt_sound(float level, const Config& c, double duck) {
    float a = level * c.haptics_gain;
    if (c.haptics.gate) {
        const float ceiling = std::clamp(c.haptics.ceiling, 0.05f, 1.0f);
        a = ceiling * soft_limit(a / ceiling);
    }
    return static_cast<float>(a * duck);
}

bool take_float(int& i, int argc, char** argv, float lo, float hi, float& out) {
    if (i + 1 >= argc) return false;
    char* end = nullptr;
    const float v = std::strtof(argv[i + 1], &end);
    if (end == argv[i + 1] || *end != '\0' || !(v >= lo && v <= hi)) {
        std::fprintf(stderr, "%s: %s is not a number from %g to %g\n", argv[i], argv[i + 1],
                     static_cast<double>(lo), static_cast<double>(hi));
        return false;
    }
    out = v;
    ++i;
    return true;
}

// `shot-kick <triggerfeel arguments> [options]`: the shot kick rehearsed on
// the pad with no game. Each real pull of the right trigger past its break
// plays the kick exactly as the DLL would (the same trigger program, tracker,
// sender and mix), followed by a made-up late sound and, if asked, a late
// rumble, as the game would send them, so the kick can be judged and tuned
// against them. Options override ow2ds.ini for this run only.
int shot_kick(int argc, char** argv) {
    std::string feel_line = "triggerfeel right";
    std::string base_args;
    Config config = load_config(module_dir(nullptr));
    ShotKickTuning& kick = config.haptics_shot_kick;
    RehearsalTuning reh;
    bool compare = false;
    int i = 2;
    for (; i < argc && std::string_view(argv[i]).rfind("--", 0) != 0; ++i)
        feel_line += std::string(" ") + argv[i];
    for (; i < argc; ++i) {
        const std::string_view o = argv[i];
        bool ok = true;
        if (o == "--base") {
            for (; i + 1 < argc && std::string_view(argv[i + 1]).rfind("--", 0) != 0; ++i)
                base_args += std::string(" ") + argv[i + 1];
        } else if (o == "--compare") {
            compare = true;
        } else if (o == "--gain") {
            ok = take_float(i, argc, argv, 0, 1, kick.gain);
        } else if (o == "--floor") {
            ok = take_float(i, argc, argv, 0, 1, kick.floor);
        } else if (o == "--min-hz") {
            ok = take_float(i, argc, argv, 20, 300, kick.min_hz);
        } else if (o == "--duck-db") {
            ok = take_float(i, argc, argv, 0, 60, kick.duck_db);
        } else if (o == "--duck-ms") {
            ok = take_float(i, argc, argv, 0, 1000, kick.duck_tail_ms);
        } else if (o == "--rumble-duck-db") {
            ok = take_float(i, argc, argv, 0, 60, kick.rumble_duck_db);
        } else if (o == "--strength") {
            ok = take_float(i, argc, argv, 0, 4, config.haptics_gain);
        } else if (o == "--audio-delay") {
            ok = take_float(i, argc, argv, 0, 500, reh.audio_delay_ms);
        } else if (o == "--audio-level") {
            ok = take_float(i, argc, argv, 0, 1, reh.audio_level);
        } else if (o == "--audio-ms") {
            ok = take_float(i, argc, argv, 10, 300, reh.audio_ms);
        } else if (o == "--audio-hz") {
            ok = take_float(i, argc, argv, 20, 300, reh.audio_hz);
        } else if (o == "--rumble-delay") {
            ok = take_float(i, argc, argv, 0, 500, reh.rumble_delay_ms);
        } else if (o == "--rumble-level") {
            ok = take_float(i, argc, argv, 0, 1, reh.rumble_level);
        } else if (o == "--rumble-ms") {
            ok = take_float(i, argc, argv, 10, 1000, reh.rumble_ms);
        } else {
            std::fprintf(stderr, "unknown option %s\n", argv[i]);
            ok = false;
        }
        if (!ok) return 2;
    }
    const auto feel = parse_command(feel_line);
    const auto* spec = feel ? std::get_if<TriggerFeelCommand>(&*feel) : nullptr;
    if (spec == nullptr || !spec->spec) {
        std::fprintf(stderr, "rejected: %s\n", feel_line.c_str());
        return 2;
    }
    if (base_args.empty())
        base_args = spec->spec->mode == FeelMode::Melee ? " feedback 4 2" : " weapon 4 6 4";
    const std::string base_line = "trigger right" + base_args;
    const auto base = parse_command(base_line);
    if (!base || !std::holds_alternative<TriggerCommand>(*base)) {
        std::fprintf(stderr, "rejected: %s\n", base_line.c_str());
        return 2;
    }
    // The rehearsal is of the kick: it is on, and so is the trigger program
    // it fires from, whatever ow2ds.ini says.
    kick.enabled = true;
    config.trigger_feel = true;
    const ShotEdge edge = spec->spec->mode == FeelMode::Charge ||
                                  spec->spec->mode == FeelMode::BurstCharge
                              ? ShotEdge::Release
                              : ShotEdge::Press;
    const auto sample = shot_train(*spec->spec, edge, 0.0, kick);
    if (!sample) {
        std::fprintf(stderr, "%s never kicks (melee)\n", feel_line.c_str());
        return 2;
    }

    auto transport = open_or_complain();
    if (!transport) return 1;
    SetConsoleCtrlHandler(on_ctrl, TRUE);
    Device device(config);
    device.attach(*transport, now_seconds());
    pump(device, 0.05);
    device.apply(*base, now_seconds());
    device.apply(*feel, now_seconds());
    pump(device, 0.05);
    HapticsShared shared(config);
    std::string why;
    std::unique_ptr<HapticsSender> sender =
        transport->connection() == Connection::Bluetooth
            ? start_bluetooth_sender(*transport, make_rehearsal_source(shared, reh), shared, why)
            : start_usb_sender(transport->info(), make_rehearsal_source(shared, reh), shared, why);
    if (!sender) {
        std::fprintf(stderr, "haptics did not start: %s\n", why.c_str());
        device.apply(ResetCommand{}, now_seconds());
        pump(device, 0.2);
        device.shutdown();
        return 1;
    }
    device.set_audio_haptics(true);

    // The ducker runs only with the gate on.
    const double sound_duck = config.haptics.gate ? shot_duck_gain(kick.duck_db) : 1.0;
    const float kick_felt = soft_limit(kick_peak(*sample));
    const float sound_free = felt_sound(reh.audio_level, config, 1.0);
    const float sound_ducked = felt_sound(reh.audio_level, config, sound_duck);
    char rumble_text[96] = "none (--rumble-level adds one)";
    if (reh.rumble_level > 0.0f)
        std::snprintf(rumble_text, sizeof(rumble_text),
                      "%.0f ms after the kick, level %.2f on both motors for %.0f ms",
                      static_cast<double>(reh.rumble_delay_ms), static_cast<double>(reh.rumble_level),
                      static_cast<double>(reh.rumble_ms));
    std::printf(
        "%s + %s through %s\n"
        "kick: amplitude %.3f (gain %.2f, floor %.2f), %.0f Hz (min %.0f), %.0f ms, %s; "
        "peak at the actuators %.3f\n"
        "late sound: %.0f ms after the kick, level %.2f, %.0f Hz, %.0f ms; through strength %.2f "
        "and ceiling %.2f about %.3f, ducked %.0f dB to about %.3f\n"
        "late rumble: %s\n"
        "duck window: from the kick to %.0f ms after the last kick ends (%s for an automatic, "
        "until release); sound -%.0f dB, game rumble -%.0f dB\n"
        "rumble_mix %.2f. Pull the right trigger past its break; Ctrl+C stops.\n",
        base_line.c_str(), feel_line.c_str(), sender->description().c_str(),
        static_cast<double>(sample->amplitude), static_cast<double>(kick.gain),
        static_cast<double>(kick.floor), static_cast<double>(sample->hz),
        static_cast<double>(kick.min_hz), static_cast<double>(sample->length_ms),
        sample->count < 0    ? "one per round while held"
        : sample->count == 1 ? (edge == ShotEdge::Release ? "one at the release" : "one per pull")
                             : "a burst per pull",
        static_cast<double>(kick_felt), static_cast<double>(reh.audio_delay_ms),
        static_cast<double>(reh.audio_level), static_cast<double>(reh.audio_hz),
        static_cast<double>(reh.audio_ms), static_cast<double>(config.haptics_gain),
        static_cast<double>(config.haptics.ceiling), static_cast<double>(sound_free),
        static_cast<double>(kick.duck_db), static_cast<double>(sound_ducked),
        rumble_text,
        static_cast<double>(sample->duck_tail_ms), sample->count < 0 ? "and" : "not",
        static_cast<double>(kick.duck_db), static_cast<double>(kick.rumble_duck_db),
        static_cast<double>(config.haptics_rumble_mix));
    std::fflush(stdout);

    if (compare)
        std::printf("--compare: shots take turns: 1 the late sound alone (shot_kick off, as the "
                    "game is today), 2 the kick and the late sound undimmed, 3 the kick with the "
                    "sound ducked as above\n");
    // With --compare, the tuning the next shot gets, in turn; the depths and
    // the kick's level travel in the train, as in the DLL.
    const auto turn_tuning = [&](std::uint32_t shot) {
        ShotKickTuning t = kick;
        if (!compare || shot % 3 == 0) return t;
        t.duck_db = 0.0f;
        t.rumble_duck_db = 0.0f;
        if (shot % 3 == 1) t.gain = 0.0f;
        return t;
    };
    ShotTracker tracker(turn_tuning(1));
    std::uint32_t shown_id = 0;
    double next_latency = now_seconds() + 1.0;
    while (device.connected() && !g_stop.load() && !sender->failed()) {
        device.poll(4, &now_seconds);
        const double now = now_seconds();
        device.update(now);
        if (const auto train = tracker.update(shot_inputs(device.program(false), true, now))) {
            shared.shot.store(*train);
            if (train->id != shown_id) {
                shown_id = train->id;
                tracker.set_tuning(turn_tuning(shown_id + 1));
                if (compare)
                    std::printf("-- shot %u is %s\n", train->id,
                                train->id % 3 == 1   ? "the late sound alone"
                                : train->id % 3 == 2 ? "kick + late sound, undimmed"
                                                     : "kick, late sound ducked");
                if (train->count < 0)
                    std::printf("-- shot %u: a kick every %d ms until release\n", train->id,
                                train->interval_ms);
                else
                    std::printf("-- shot %u: %d kick%s\n", train->id, train->count,
                                train->count == 1 ? "" : "s");
            }
        }
        if (now >= next_latency) {
            next_latency = now + 1.0;
            const LatencyStat::Summary s = shared.kick_delay.take();
            if (s.count > 0)
                std::printf("   press to report: mean %.1f ms, max %.1f ms (%llu), peak sent %.3f\n",
                            s.mean_ms, s.max_ms, static_cast<unsigned long long>(s.count),
                            static_cast<double>(shared.take_peak()));
        }
        std::fflush(stdout);
    }
    const bool failed = sender->failed();
    sender.reset();
    device.set_audio_haptics(false);
    std::printf("releasing the trigger%s\n", failed ? "; the haptics stream gave up" : "");
    device.apply(ResetCommand{}, now_seconds());
    pump(device, 0.2);
    device.shutdown();
    return failed || device.connected() ? 1 : 0;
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

void print_gate_line(double second, float raw, float gated, double open_fraction) {
    // A bar per level so a terminal shows the gate working at a glance.
    const auto bar = [](float level) {
        const int n = std::clamp(static_cast<int>(level * 20.0f + 0.5f), 0, 20);
        return std::string(static_cast<std::size_t>(n), '#') + std::string(static_cast<std::size_t>(20 - n), '.');
    };
    std::printf("%5.0f s  raw %.3f %s  gated %.3f %s  gate open %3.0f%%\n", second,
                static_cast<double>(raw), bar(raw).c_str(), static_cast<double>(gated),
                bar(gated).c_str(), open_fraction * 100.0);
    std::fflush(stdout);
}

// The capture half on its own: what the default output device would make the
// actuators do, with the gate as configured.
int haptics_capture(int seconds) {
    const Config config = load_config(module_dir(nullptr));
    HapticsShared shared(config);
    auto capture = AudioCapture::start(shared, HapticsSource::Endpoint, [](const std::string& text) {
        std::printf("%s\n", text.c_str());
        std::fflush(stdout);
    });
    if (!capture) {
        std::fprintf(stderr, "the capture thread did not start\n");
        return 1;
    }
    std::printf("raw: after the filters; gated: what reaches the actuators before strength\n");
    std::vector<StereoFrame> drain;
    for (int second = 1; second <= seconds; ++second) {
        Sleep(1000);
        drain.assign(shared.ring.available(), StereoFrame{});
        shared.ring.read(drain);  // keeps the ring from filling; the levels come from the stats
        const std::uint64_t open = shared.gate_open_frames.exchange(0);
        const std::uint64_t frames = shared.gate_frames.exchange(0);
        print_gate_line(second, HapticsShared::take_max(shared.raw_peak_bits),
                        HapticsShared::take_max(shared.gated_peak_bits),
                        frames == 0 ? 0.0 : static_cast<double>(open) / static_cast<double>(frames));
        if (!shared.capture_running) std::printf("        (not capturing)\n");
    }
    return 0;
}

std::optional<std::vector<std::uint8_t>> read_file(const char* path) {
    // fopen_s where MSVC has it: plain fopen draws a deprecation warning there.
    std::FILE* f = nullptr;
#ifdef _MSC_VER
    if (fopen_s(&f, path, "rb") != 0) f = nullptr;
#else
    f = std::fopen(path, "rb");
#endif
    if (f == nullptr) return std::nullopt;
    std::vector<std::uint8_t> bytes;
    std::uint8_t chunk[65536];
    std::size_t n = 0;
    while ((n = std::fread(chunk, 1, sizeof(chunk), f)) > 0) bytes.insert(bytes.end(), chunk, chunk + n);
    std::fclose(f);
    return bytes;
}

// Recorded game audio through the whole chain to the pad: the capture-side
// filters and gate, then the game's mixer and sender.
int haptics_file(const char* path) {
    const auto bytes = read_file(path);
    if (!bytes) {
        std::fprintf(stderr, "cannot read %s\n", path);
        return 1;
    }
    const auto wav = parse_wav(*bytes);
    if (!wav) {
        std::fprintf(stderr, "not a 16-bit PCM or 32-bit float WAV file\n");
        return 1;
    }
    if (!haptics_input_rate_supported(wav->sample_rate)) {
        std::fprintf(stderr,
                     "%u Hz is not a multiple of 3000 Hz; convert it first, for example\n"
                     "  ffmpeg -i in.wav -ar 48000 out.wav\n",
                     wav->sample_rate);
        return 1;
    }
    const Config config = load_config(module_dir(nullptr));
    AudioHapticsProcessor processor(wav->sample_rate, config.haptics_lowpass_hz, config.haptics);
    std::vector<StereoFrame> haptic;
    std::vector<StereoFrame> second;
    const std::size_t per_second = wav->sample_rate;
    std::printf("%s: %u Hz, %u channels, %.1f s\n", path, wav->sample_rate, wav->channels,
                static_cast<double>(wav->frames()) / wav->sample_rate);
    for (std::size_t start = 0; start < wav->frames(); start += per_second) {
        second.clear();
        const std::size_t end = std::min(wav->frames(), start + per_second);
        for (std::size_t i = start; i < end; ++i) {
            second.push_back(downmix_to_stereo(std::span<const float>(
                wav->samples.data() + i * wav->channels, wav->channels)));
        }
        processor.process(second, haptic);
        const HapticsGateStats s = processor.take_stats();
        print_gate_line(static_cast<double>(end) / wav->sample_rate, s.raw_peak, s.gated_peak,
                        s.frames == 0 ? 0.0 : static_cast<double>(s.open_frames) / s.frames);
    }

    auto transport = open_or_complain();
    if (!transport) return 1;
    HapticsShared shared(config);
    Device device(config);
    device.attach(*transport, now_seconds());
    const double length = static_cast<double>(haptic.size()) / kHapticsRate;
    std::string why;
    std::unique_ptr<HapticsSender> sender =
        transport->connection() == Connection::Bluetooth
            ? start_bluetooth_sender(*transport, make_frames_source(std::move(haptic), shared), shared, why)
            : start_usb_sender(transport->info(), make_frames_source(std::move(haptic), shared), shared, why);
    if (!sender) {
        std::fprintf(stderr, "haptics did not start: %s\n", why.c_str());
        return 1;
    }
    device.set_audio_haptics(true);
    std::printf("playing %.1f s through %s\n", length, sender->description().c_str());
    std::fflush(stdout);
    const double end = now_seconds() + length + 0.3;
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
    std::printf("sent %llu, %llu write failures, peak level %.2f%s\n",
                static_cast<unsigned long long>(shared.sent.load()),
                static_cast<unsigned long long>(shared.write_failures.load()),
                static_cast<double>(shared.take_peak()), failed ? "; the stream gave up" : "");
    return failed || !device.connected() ? 1 : 0;
}

int main(int argc, char** argv) {
    try {
        if (argc < 2) return usage();
        const std::string cmd = argv[1];
        if (cmd == "list" && argc == 2) return list();
        if (cmd == "config") return config_main(argc, argv);
        if (cmd == "monitor" && argc == 2) return monitor();
        if (cmd == "send" && argc == 2) return send(false);
        if (cmd == "send" && argc == 3 && std::strcmp(argv[2], "--hold") == 0) return send(true);
        if (cmd == "pipe" && argc == 2) return pipe();
        if (cmd == "trigger-cal" && argc >= 3) return trigger_cal(argc, argv);
        if (cmd == "trigger-feel" && argc >= 4) return trigger_feel(argc, argv);
        if (cmd == "shot-kick" && argc >= 4) return shot_kick(argc, argv);
        if (cmd == "haptics-test" && argc == 2) return haptics_test();
        if (cmd == "haptics-capture" && argc == 2) return haptics_capture(60);
        if (cmd == "haptics-capture" && argc == 3) {
            const int seconds = std::atoi(argv[2]);
            if (seconds > 0) return haptics_capture(seconds);
        }
        if (cmd == "haptics-file" && argc == 3) return haptics_file(argv[2]);
        return usage();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
