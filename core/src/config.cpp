#include "ow2ds/config.h"

#include <charconv>
#include <optional>
#include <string_view>

namespace ow2ds {
namespace {

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && is_space(s.front())) s.remove_prefix(1);
    while (!s.empty() && is_space(s.back())) s.remove_suffix(1);
    return s;
}

// ASCII-only on purpose: <cctype> is locale-dependent and the input may be
// arbitrary bytes.
std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

std::optional<bool> parse_bool(std::string_view v) {
    const std::string s = lower(v);
    if (s == "1" || s == "true" || s == "yes" || s == "on") return true;
    if (s == "0" || s == "false" || s == "no" || s == "off") return false;
    return std::nullopt;
}

std::optional<int> parse_uint(std::string_view v, int max) {
    if (v.empty() || v.size() > 4) return std::nullopt;
    for (char c : v)
        if (c < '0' || c > '9') return std::nullopt;
    int n = 0;
    auto [p, ec] = std::from_chars(v.data(), v.data() + v.size(), n);
    if (ec != std::errc{} || p != v.data() + v.size() || n > max) return std::nullopt;
    return n;
}

// Hand-rolled because floating-point from_chars is missing from some libc++
// versions, and strtod follows the process locale (a comma-decimal locale
// would misread "1.5"). Accepts digits with an optional fractional part only.
std::optional<float> parse_float(std::string_view v, float max) {
    if (v.empty() || v.size() > 18) return std::nullopt;
    std::uint64_t mantissa = 0;
    std::uint64_t divisor = 1;
    bool seen_dot = false;
    bool seen_digit = false;
    bool digit_after_dot = false;
    for (char c : v) {
        if (c == '.') {
            if (seen_dot) return std::nullopt;
            seen_dot = true;
        } else if (c >= '0' && c <= '9') {
            seen_digit = true;
            if (seen_dot) {
                digit_after_dot = true;
                divisor *= 10;
            }
            mantissa = mantissa * 10 + static_cast<std::uint64_t>(c - '0');
        } else {
            return std::nullopt;
        }
    }
    if (!seen_digit || (seen_dot && !digit_after_dot)) return std::nullopt;
    const double value = static_cast<double>(mantissa) / static_cast<double>(divisor);
    if (value > static_cast<double>(max)) return std::nullopt;
    return static_cast<float>(value);
}

std::optional<Rgb> parse_rgb(std::string_view v) {
    int parts[3];
    for (int i = 0; i < 3; ++i) {
        const std::size_t comma = v.find(',');
        if ((i < 2) != (comma != std::string_view::npos)) return std::nullopt;
        const auto n = parse_uint(trim(v.substr(0, comma)), 255);
        if (!n) return std::nullopt;
        parts[i] = *n;
        if (i < 2) v.remove_prefix(comma + 1);
    }
    return Rgb{static_cast<std::uint8_t>(parts[0]), static_cast<std::uint8_t>(parts[1]),
               static_cast<std::uint8_t>(parts[2])};
}

std::optional<float> parse_float_in(std::string_view v, float min, float max) {
    const auto f = parse_float(v, max);
    if (!f || *f < min) return std::nullopt;
    return f;
}

void apply(Config& c, std::string_view section, std::string_view key, std::string_view value) {
    auto set_bool = [&](bool& out) {
        if (auto b = parse_bool(value)) out = *b;
    };
    if (section == "general") {
        if (key == "enabled") set_bool(c.enabled);
        else if (key == "log") set_bool(c.log);
    } else if (section == "input") {
        if (key == "slot") {
            if (lower(value) == "auto") c.slot = -1;
            else if (auto n = parse_uint(value, 3)) c.slot = *n;
        } else if (key == "touchpad_as_back") {
            set_bool(c.touchpad_as_back);
        }
    } else if (section == "rumble") {
        if (key == "enabled") set_bool(c.rumble_enabled);
        else if (key == "scale") {
            if (auto f = parse_float(value, 2.0f)) c.rumble_scale = *f;
        } else if (key == "timeout_seconds") {
            if (auto f = parse_float(value, 60.0f)) c.rumble_timeout_seconds = *f;
        }
    } else if (section == "lightbar") {
        if (key == "color") {
            if (auto rgb = parse_rgb(value)) c.lightbar_color = *rgb;
        } else if (key == "player_leds") {
            if (auto n = parse_uint(value, 31)) c.player_leds = static_cast<std::uint8_t>(*n);
        }
    } else if (section == "haptics") {
        const std::string v = lower(value);
        if (key == "mode") {
            if (v == "audio") c.haptics_mode = HapticsMode::Audio;
            else if (v == "classic") c.haptics_mode = HapticsMode::Classic;
            else if (v == "off") c.haptics_mode = HapticsMode::Off;
        } else if (key == "source") {
            if (v == "process") c.haptics_source = HapticsSource::Process;
            else if (v == "endpoint") c.haptics_source = HapticsSource::Endpoint;
            else if (v == "none") c.haptics_source = HapticsSource::None;
        } else if (key == "gain") {
            if (auto f = parse_float_in(value, 0.0f, 4.0f)) c.haptics_gain = *f;
        } else if (key == "lowpass_hz") {
            if (auto f = parse_float_in(value, 40.0f, 1000.0f)) c.haptics_lowpass_hz = *f;
        } else if (key == "rumble_mix") {
            if (auto f = parse_float_in(value, 0.0f, 2.0f)) c.haptics_rumble_mix = *f;
        } else if (key == "rumble_low_hz") {
            if (auto f = parse_float_in(value, 20.0f, 500.0f)) c.haptics_rumble_low_hz = *f;
        } else if (key == "rumble_high_hz") {
            if (auto f = parse_float_in(value, 20.0f, 500.0f)) c.haptics_rumble_high_hz = *f;
        }
    } else if (section == "triggers") {
        if (key == "enabled") set_bool(c.triggers_enabled);
        else if (key == "strength_scale") {
            if (auto f = parse_float(value, 1.0f)) c.trigger_strength_scale = *f;
        }
    }
}

}  // namespace

Config parse_config(std::string_view text) {
    Config config;
    std::string section;
    while (!text.empty()) {
        const std::size_t nl = text.find('\n');
        std::string_view line = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);

        // No value in this format contains ';' or '#', so a trailing comment
        // can be cut at the first one.
        line = line.substr(0, line.find_first_of(";#"));
        line = trim(line);
        if (line.empty()) continue;

        if (line.front() == '[') {
            if (line.back() == ']') section = lower(trim(line.substr(1, line.size() - 2)));
            else section.clear();
            continue;
        }
        const std::size_t eq = line.find('=');
        if (eq == std::string_view::npos) continue;
        apply(config, section, lower(trim(line.substr(0, eq))), trim(line.substr(eq + 1)));
    }
    return config;
}

std::string default_config_text() {
    return
        "; OW2 DualSense configuration. Invalid or out-of-range values are\n"
        "; ignored and the default is used instead.\n"
        "\n"
        "[general]\n"
        "; Set to no to make the proxy pass everything through to the real XInput.\n"
        "enabled = yes\n"
        "; Write a log file next to the DLL.\n"
        "log = yes\n"
        "\n"
        "[input]\n"
        "; XInput slot to present the DualSense in: auto, or 0 to 3.\n"
        "slot = auto\n"
        "; Treat the touchpad click as the Back/View button.\n"
        "touchpad_as_back = yes\n"
        "\n"
        "[rumble]\n"
        "; Forward game vibration to the controller.\n"
        "enabled = yes\n"
        "; Multiplier on vibration strength, 0.0 to 2.0.\n"
        "scale = 1.0\n"
        "; Stop the motors when the game has sent no rumble request for this many\n"
        "; seconds, in case it never stops them itself. 0 keeps the rumble until the\n"
        "; game changes it, as XInput does. Up to 60.\n"
        "timeout_seconds = 0\n"
        "\n"
        "[lightbar]\n"
        "; Lightbar colour as red,green,blue, each 0 to 255.\n"
        "color = 0,0,255\n"
        "; Player indicator LEDs as a bit mask, 0 to 31.\n"
        "player_leds = 0\n"
        "\n"
        "[triggers]\n"
        "; Enable adaptive trigger effects.\n"
        "enabled = yes\n"
        "; Multiplier on trigger effect strength, 0.0 to 1.0.\n"
        "strength_scale = 1.0\n"
        "\n"
        "[haptics]\n"
        "; audio: the actuators play the game's sound (low frequencies only) plus its\n"
        ";   rumble. classic: emulated rumble motors, as before. off: no rumble at all.\n"
        "mode = audio\n"
        "; Where the game's sound comes from: process (this game only), endpoint (all\n"
        "; sound on the default output device), or none (rumble only). process falls\n"
        "; back to endpoint when Windows cannot capture one process.\n"
        "source = process\n"
        "; Strength of the sound in the actuators, 0.0 to 4.0.\n"
        "gain = 1.0\n"
        "; Sound above this frequency is not felt, 40 to 1000 Hz.\n"
        "lowpass_hz = 200\n"
        "; Strength of the game's own rumble in the actuators, 0.0 to 2.0.\n"
        "rumble_mix = 1.0\n"
        "; Frequencies that stand in for the heavy and light rumble motors, 20 to 500 Hz.\n"
        "rumble_low_hz = 70\n"
        "rumble_high_hz = 180\n";
}

}  // namespace ow2ds
