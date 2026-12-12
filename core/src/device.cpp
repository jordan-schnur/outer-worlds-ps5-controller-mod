#include "ow2ds/device.h"

#include "ow2ds/protocol.h"
#include "ow2ds/trigger_effects.h"

#include <array>
#include <cstdio>
#include <type_traits>

namespace ow2ds {
namespace {

// Bluetooth full reports are 78 bytes; anything a driver hands back beyond
// this is not a report we can parse anyway.
constexpr std::size_t kMaxInputReport = 128;

bool is_vibration(const TriggerArgs& a) {
    return std::holds_alternative<TriggerVibration>(a) ||
           std::holds_alternative<TriggerMultiVibration>(a);
}

bool trigger_settings_differ(const Config& a, const Config& b) {
    return a.effects != b.effects || a.game_triggers != b.game_triggers ||
           a.triggers_enabled != b.triggers_enabled ||
           a.trigger_strength_scale != b.trigger_strength_scale ||
           a.trigger_resistance_scale != b.trigger_resistance_scale ||
           a.trigger_vibration_scale != b.trigger_vibration_scale || !(a.actuation == b.actuation);
}

}  // namespace

std::string describe(const ReportInfo& report) {
    char text[64];
    std::snprintf(text, sizeof(text), "id 0x%02X, %llu bytes, %s", report.id,
                  static_cast<unsigned long long>(report.length),
                  report.parsed ? "parsed" : "not parsed");
    return text;
}

Device::Device(const Config& config)
    : config_(config), lightbar_(config.lightbar_color), player_leds_(config.player_leds) {
    lightbar_.set_flashing(config.lightbar_flashing);
}

Rgb Device::resting_color() const {
    if (!config_.lightbar_resting_custom && game_resting_) return *game_resting_;
    return config_.lightbar_color;
}

Rgb Device::present(Rgb c) const {
    if (!config_.lightbar_enabled || !config_.game_lightbar) return Rgb{0, 0, 0};
    const float b = config_.lightbar_brightness;
    if (b >= 1.0f) return c;
    // NaN and negatives are dark, the safe side for a player who dimmed it.
    const float f = b > 0.0f ? b : 0.0f;
    const auto dim = [f](std::uint8_t v) {
        return static_cast<std::uint8_t>(static_cast<float>(v) * f + 0.5f);
    };
    return Rgb{dim(c.r), dim(c.g), dim(c.b)};
}

void Device::set_config(const Config& config, double) {
    const Config old = config_;
    config_ = config;
    lightbar_.set_default(resting_color());
    lightbar_.set_flashing(config.lightbar_flashing);
    if (old.player_leds != config.player_leds) player_leds_ = config.player_leds;
    if (old.haptics_gain != config.haptics_gain) haptics_gain_.reset();
    if (trigger_settings_differ(old, config)) refresh_triggers(true, true);
}

void Device::refresh_triggers(bool left, bool right) {
    for (const bool is_left : {true, false}) {
        if (is_left ? !left : !right) continue;
        const TriggerArgs& requested = is_left ? left_requested_ : right_requested_;
        TriggerEffect effect = trigger_off();
        TriggerArgs args = TriggerOff{};
        if (config_.triggers_enabled && config_.effects && config_.game_triggers) {
            const float kind = is_vibration(requested) ? config_.trigger_vibration_scale
                                                       : config_.trigger_resistance_scale;
            args = scale_trigger(requested, config_.trigger_strength_scale * kind);
            const auto encoded = encode_trigger(args);
            // The parser has already range-checked the arguments, so this
            // only guards against a future mismatch between the two; an
            // unencodable effect changes nothing.
            if (!encoded) continue;
            effect = *encoded;
        }
        (is_left ? left_trigger_ : right_trigger_) = effect;
        set_trigger_args(is_left, !is_left, args);
    }
}

void Device::attach(IHidTransport& transport, double) {
    transport_ = &transport;
    connection_ = transport.connection();
    needs_setup_ = true;
    last_report_.reset();
    last_failure_.reset();
    has_written_state_ = false;
    has_written_ = false;
    // Buttons held when the old connection dropped must not stay latched.
    if (!(raw_ == ControllerState{})) {
        raw_ = ControllerState{};
        // A fresh connection starts released, so the hysteresis must too.
        left_actuation_ = Actuation{};
        right_actuation_ = Actuation{};
        left_actuation_.set_effect(left_args_, config_.actuation);
        right_actuation_.set_effect(right_args_, config_.actuation);
        refresh_state();
    }
}

bool Device::refresh_state() {
    ControllerState next = raw_;
    next.l2 = left_actuation_.report(raw_.l2, raw_.l2_status);
    next.r2 = right_actuation_.report(raw_.r2, raw_.r2_status);
    // Diagnostics only: a status change the game cannot see must not look
    // like new input to it.
    next.l2_status = 0;
    next.r2_status = 0;
    next.trigger_effects = 0;
    if (next == state_) return false;
    state_ = next;
    ++packet_;
    return true;
}

void Device::set_trigger_args(bool left, bool right, const TriggerArgs& args) {
    if (left) {
        left_args_ = args;
        left_actuation_.set_effect(args, config_.actuation);
    }
    if (right) {
        right_args_ = args;
        right_actuation_.set_effect(args, config_.actuation);
    }
    refresh_state();
}

void Device::detach() noexcept { transport_ = nullptr; }

bool Device::poll(int timeout_ms) {
    if (transport_ == nullptr) return false;
    std::array<std::uint8_t, kMaxInputReport> buffer{};
    std::size_t size = 0;
    const ReadResult result = transport_->read(buffer, size, timeout_ms);
    if (result == ReadResult::Failed) {
        detach();
        return false;
    }
    if (result != ReadResult::Data || size > buffer.size()) return false;
    const auto parsed =
        parse_input_report(connection_, std::span<const std::uint8_t>(buffer.data(), size));
    ++stats_.reports_read;
    last_report_ = ReportInfo{size > 0 ? buffer[0] : std::uint8_t{0}, size, parsed.has_value()};
    if (!parsed) {
        ++stats_.parse_failures;
        last_failure_ = last_report_;
        return false;
    }
    if (*parsed == raw_) return false;
    raw_ = *parsed;
    // A raw change the actuation hides (a pull inside the click) is not news
    // to the game, so its packet number stays put.
    return refresh_state();
}

void Device::apply(const Command& command, double now) {
    std::visit(
        [&](const auto& c) {
            using T = std::decay_t<decltype(c)>;
            if constexpr (std::is_same_v<T, TriggerCommand>) {
                const bool left = c.side != TriggerSide::Right;
                const bool right = c.side != TriggerSide::Left;
                if (left) left_requested_ = c.args;
                if (right) right_requested_ = c.args;
                refresh_triggers(left, right);
            } else if constexpr (std::is_same_v<T, LightbarSolid> ||
                                 std::is_same_v<T, LightbarCycle> ||
                                 std::is_same_v<T, LightbarRainbow>) {
                lightbar_.set(c, now);
            } else if constexpr (std::is_same_v<T, LightbarReset>) {
                lightbar_.reset(now);
            } else if constexpr (std::is_same_v<T, LightbarResting>) {
                game_resting_ = c.color;
                lightbar_.set_default(resting_color());
            } else if constexpr (std::is_same_v<T, PlayerLedsCommand>) {
                player_leds_ = c.mask;
            } else if constexpr (std::is_same_v<T, MicLedCommand>) {
                mic_led_ = c.led;
            } else if constexpr (std::is_same_v<T, HapticsPauseCommand>) {
                haptics_paused_ = c.paused;
            } else if constexpr (std::is_same_v<T, HapticsGainCommand>) {
                haptics_gain_ = static_cast<float>(c.percent) / 100.0f;
            } else if constexpr (std::is_same_v<T, ResetCommand>) {
                left_requested_ = TriggerOff{};
                right_requested_ = TriggerOff{};
                refresh_triggers(true, true);
                lightbar_.reset(now);
                // A client that paused haptics for a menu and then reset (or
                // left) must not leave them silent for good.
                haptics_paused_ = false;
            }
            // HelloCommand carries nothing to act on.
        },
        command);
}

void Device::set_rumble(Rumble rumble, double request_time) {
    rumble_ = rumble;
    rumble_time_ = request_time;
}

void Device::client_disconnected(double now) { apply(ResetCommand{}, now); }

Rumble Device::effective_rumble(double now) const {
    if (!config_.effects || !config_.game_rumble) return Rumble{0, 0};
    const bool rumbling = rumble_.low != 0 || rumble_.high != 0;
    const double timeout = config_.rumble_timeout_seconds;
    if (rumbling && (!(timeout > 0.0) || now - rumble_time_ <= timeout)) return rumble_;
    return Rumble{0, 0};
}

OutputState Device::output_at(double now) const {
    OutputState s;
    s.audio_haptics = audio_haptics_;
    if (!audio_haptics_) {
        const Rumble r = effective_rumble(now);
        s.rumble_low = r.low;
        s.rumble_high = r.high;
    }
    s.lightbar = present(lightbar_.color_at(now));
    s.player_leds = player_leds_;
    s.mic_led = mic_led_;
    s.left_trigger = left_trigger_;
    s.right_trigger = right_trigger_;
    return s;
}

void Device::update(double now) {
    if (transport_ == nullptr) return;
    // A clock that steps backwards must not stall output for good. The slack
    // keeps a caller ticking at exactly the interval from losing every other
    // write to rounding.
    constexpr double kSlack = 1e-9;
    if (has_written_ && now >= last_write_time_ &&
        now - last_write_time_ < kWriteInterval - kSlack) {
        return;
    }

    if (needs_setup_) {
        if (write(build_lightbar_setup_report(connection_, next_sequence()), now)) {
            needs_setup_ = false;
        }
        return;
    }

    const OutputState out = output_at(now);
    if (has_written_state_ && out == last_written_) return;
    if (write(build_output_report(connection_, out, next_sequence()), now)) {
        last_written_ = out;
        has_written_state_ = true;
    }
}

OutputState Device::final_state() const {
    OutputState s;
    s.lightbar = present(resting_color());
    s.player_leds = player_leds_;
    s.mic_led = mic_led_;
    return s;
}

std::vector<std::uint8_t> Device::final_report() const {
    if (transport_ == nullptr) return {};
    return build_output_report(connection_, final_state(), sequence_);
}

void Device::shutdown() {
    if (transport_ == nullptr) return;
    transport_->write(build_output_report(connection_, final_state(), next_sequence()));
    detach();
}

bool Device::write(const std::vector<std::uint8_t>& report, double now) {
    if (!transport_->write(report)) {
        ++stats_.write_failures;
        detach();
        return false;
    }
    ++stats_.writes;
    has_written_ = true;
    last_write_time_ = now;
    return true;
}

std::uint8_t Device::next_sequence() {
    const std::uint8_t s = sequence_;
    sequence_ = static_cast<std::uint8_t>((sequence_ + 1) & 0x0F);
    return s;
}

}  // namespace ow2ds
