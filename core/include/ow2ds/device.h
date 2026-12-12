#pragma once

#include "ow2ds/actuation.h"
#include "ow2ds/command.h"
#include "ow2ds/config.h"
#include "ow2ds/controller_state.h"
#include "ow2ds/lightbar.h"
#include "ow2ds/output_state.h"
#include "ow2ds/transport.h"
#include "ow2ds/trigger_program.h"
#include "ow2ds/xinput_map.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ow2ds {

// One input report as read, for diagnostics: whether the pad is sending the
// reports we expect (a Bluetooth pad stuck in short mode sends id 0x01).
struct ReportInfo {
    std::uint8_t id = 0;  // 0 for an empty read
    std::size_t length = 0;
    bool parsed = false;

    bool operator==(const ReportInfo&) const = default;
};

// "id 0x31, 78 bytes, parsed"
std::string describe(const ReportInfo& report);

// Running totals since construction; the caller takes differences.
struct DeviceStats {
    std::uint64_t reports_read = 0;
    std::uint64_t parse_failures = 0;
    std::uint64_t writes = 0;
    std::uint64_t write_failures = 0;

    bool operator==(const DeviceStats&) const = default;
};

// One controller's session. It outlives any single connection: commands,
// rumble and the light bar keep their state while the pad is away, and are
// replayed in full when attach() hands it a new transport.
//
// Single-threaded: the owner calls everything from one thread. Time is passed
// in as seconds on any monotonic clock, so tests control it.
class Device {
public:
    // About 60 Hz: fast enough for a smooth light bar animation, slow enough
    // that Bluetooth never queues output reports behind each other.
    static constexpr double kWriteInterval = 1.0 / 60.0;

    explicit Device(const Config& config);

    // Starts a connection. The next update() sends the light bar setup
    // report, and the one after that the full current state. The transport
    // must stay alive until detach(), shutdown() or a failure detaches it.
    void attach(IHidTransport& transport, double now);
    void detach() noexcept;
    bool connected() const noexcept { return transport_ != nullptr; }
    // The last attached connection kind; meaningful while connected().
    Connection connection() const noexcept { return connection_; }

    // Reads at most one input report. True when the state changed. A read
    // failure detaches. `now` times the trigger program's press; without it
    // the last time given to any call is used.
    bool poll(int timeout_ms, double now);
    bool poll(int timeout_ms) { return poll(timeout_ms, now_); }
    // As above, timed by `clock` once the read returns, so a press is not
    // dated before a read that blocked for up to `timeout_ms`.
    bool poll(int timeout_ms, double (*clock)());
    // What the game is shown: the pad as read, except that the triggers go
    // through the actuation rules (actuation.h). The raw values stay in
    // raw_state() for diagnostics.
    const ControllerState& state() const noexcept { return state_; }
    const ControllerState& raw_state() const noexcept { return raw_; }
    // The press and release points of the effect on each trigger.
    const ActuationPoints& left_points() const noexcept { return left_actuation_.points(); }
    const ActuationPoints& right_points() const noexcept { return right_actuation_.points(); }
    ActuationMethod left_method() const noexcept { return left_actuation_.method(); }
    ActuationMethod right_method() const noexcept { return right_actuation_.method(); }
    // Once per effect on that trigger, when enough of a pull has been seen:
    // the raw range of each status and zone, the measured zone mapping.
    std::optional<TravelSummary> take_travel(bool left) {
        return (left ? left_actuation_ : right_actuation_).take_travel();
    }
    const TravelSummary& travel(bool left) const noexcept {
        return (left ? left_actuation_ : right_actuation_).travel();
    }
    // The trigger program of each side, and the effect it puts on the
    // trigger at `now` (the game's effect when no triggerfeel line is set).
    const TriggerProgram& program(bool left) const noexcept {
        return left ? left_program_ : right_program_;
    }
    TriggerArgs trigger_output(bool left, double now) const;
    // Increments only when state() changes, as XInput's dwPacketNumber must.
    std::uint32_t packet() const noexcept { return packet_; }

    const DeviceStats& stats() const noexcept { return stats_; }
    // The most recent report read on this connection, and the most recent one
    // that did not parse.
    const std::optional<ReportInfo>& last_report() const noexcept { return last_report_; }
    const std::optional<ReportInfo>& last_failure() const noexcept { return last_failure_; }

    void apply(const Command& command, double now);
    // Applies changed settings at once (docs/install.md says which are live):
    // trigger effects are re-scaled from what the client last asked for, the
    // light bar re-presented, a new [haptics] gain replaces a pipe `haptics
    // gain`. Settings that need a restart are stored but change nothing here.
    void set_config(const Config& config, double now);
    const Config& config() const noexcept { return config_; }
    // request_time is when the game asked, so a queued request ages correctly
    // against Config::rumble_timeout_seconds (0: the rumble holds until
    // changed, as XInput's does).
    void set_rumble(Rumble rumble, double request_time);
    // Treated as `reset`: the client that set the triggers is gone.
    void client_disconnected(double now);

    // While true, the state report leaves the actuators to the audio haptics
    // stream and carries no emulated rumble. The caller sets it once a
    // stream runs and clears it when the stream stops.
    void set_audio_haptics(bool on) noexcept { audio_haptics_ = on; }
    bool audio_haptics() const noexcept { return audio_haptics_; }
    // From the pipe: whether the audio-derived haptics are paused, and the
    // live strength that replaces [haptics] gain once one has been sent.
    bool haptics_paused() const noexcept { return haptics_paused_; }
    // Paused, or switched off by [general] effects or the game's own
    // vibration setting: the audio haptics should play silence.
    bool haptics_silenced() const noexcept {
        return haptics_paused_ || !config_.effects || !config_.game_rumble;
    }
    // The UI ticks ignore the pause (they are wanted in menus) but not the
    // switches that turn haptics off.
    bool ui_ticks_allowed() const noexcept { return config_.effects && config_.game_rumble; }
    std::optional<float> haptics_gain_override() const noexcept { return haptics_gain_; }

    // The game's rumble after the timeout, whichever way it is delivered.
    Rumble effective_rumble(double now) const;

    // What the pad should be showing at `now`.
    OutputState output_at(double now) const;

    // Writes at most one output report, when it is due: never more often than
    // kWriteInterval, and only when the output differs from the last one
    // written. A write failure detaches.
    void update(double now);

    // Writes a final report (triggers released, rumble zero, default light
    // bar) regardless of the write interval, then detaches.
    void shutdown();

    // The bytes shutdown() would write, for a caller that must send them
    // without running this object (a DLL being unloaded). Empty when not
    // connected.
    std::vector<std::uint8_t> final_report() const;

private:
    OutputState final_state() const;
    bool write(const std::vector<std::uint8_t>& report, double now);
    std::uint8_t next_sequence();

    Config config_;
    IHidTransport* transport_ = nullptr;
    Connection connection_ = Connection::Usb;

    // Rebuilds state_ from raw_ through the actuation rules; true on change.
    bool refresh_state();
    void set_trigger_args(bool left, bool right, const TriggerArgs& args);
    // Re-derives the effect each side plays from what the client asked for
    // and the current settings.
    void refresh_triggers(bool left, bool right);
    // Re-applies the firing description each side was sent, under the
    // current [triggers] feel settings.
    void refresh_feel(bool left, bool right);
    Rgb resting_color() const;
    // What the light bar shows for a colour: off, dimmed or as is.
    Rgb present(Rgb color) const;
    // After a change to a program: the actuation judges presses by its armed effect.
    void rearm(bool left, bool right);

    ControllerState raw_;
    ControllerState state_;
    // The effect each trigger carries, kept to rebuild the actuation on attach.
    TriggerArgs left_args_ = TriggerOff{};
    TriggerArgs right_args_ = TriggerOff{};
    // What the client asked for, before scaling, so a settings change can
    // re-derive the effect.
    TriggerArgs left_requested_ = TriggerOff{};
    TriggerArgs right_requested_ = TriggerOff{};
    // The firing description the client last sent each side, kept so a
    // settings change can re-apply or withhold it.
    std::optional<FeelSpec> left_feel_;
    std::optional<FeelSpec> right_feel_;
    // From `lightbar resting`.
    std::optional<Rgb> game_resting_;
    Actuation left_actuation_;
    Actuation right_actuation_;
    // Per-weapon feel on top of the game's effect (docs/trigger-feel.md).
    // Idle, and invisible, until a triggerfeel line arrives.
    TriggerProgram left_program_;
    TriggerProgram right_program_;
    double now_ = 0.0;
    bool read_report(int timeout_ms, double now, double (*clock)());
    std::uint32_t packet_ = 0;
    DeviceStats stats_;
    std::optional<ReportInfo> last_report_;
    std::optional<ReportInfo> last_failure_;

    LightbarAnimator lightbar_;
    TriggerEffect left_trigger_;
    TriggerEffect right_trigger_;
    std::uint8_t player_leds_;
    MicLed mic_led_ = MicLed::Off;
    bool audio_haptics_ = false;
    bool haptics_paused_ = false;
    std::optional<float> haptics_gain_;
    Rumble rumble_{0, 0};
    double rumble_time_ = 0.0;

    bool needs_setup_ = false;
    bool has_written_state_ = false;
    OutputState last_written_;
    bool has_written_ = false;
    double last_write_time_ = 0.0;
    std::uint8_t sequence_ = 0;
};

}  // namespace ow2ds
