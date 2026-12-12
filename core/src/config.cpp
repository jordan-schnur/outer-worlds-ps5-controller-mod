#include "ow2ds/config.h"

#include <algorithm>
#include <charconv>
#include <optional>
#include <utility>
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
    // A leading '-' is allowed only where the range goes below zero (the dB
    // keys); parse_float itself takes digits and one point.
    const bool negative = !v.empty() && v.front() == '-';
    if (negative) {
        if (min >= 0.0f) return std::nullopt;
        v.remove_prefix(1);
    }
    const auto f = parse_float(v, negative ? -min : max);
    if (!f) return std::nullopt;
    const float value = negative ? -*f : *f;
    if (value < min || value > max) return std::nullopt;
    return value;
}

struct FloatKey {
    const char* name;
    float HapticsTuning::*member;
    float min, max;
};

// Ranges are ours: wide enough to tune by feel, narrow enough that a typo
// cannot make a filter unstable or a timer meaningless.
constexpr FloatKey kTuningFloats[] = {
    {"highpass_hz", &HapticsTuning::highpass_hz, 0.0f, 200.0f},
    {"ceiling", &HapticsTuning::ceiling, 0.05f, 1.0f},
    {"fast_attack_ms", &HapticsTuning::fast_attack_ms, 0.0f, 100.0f},
    {"fast_release_ms", &HapticsTuning::fast_release_ms, 1.0f, 2000.0f},
    {"slow_attack_ms", &HapticsTuning::slow_attack_ms, 1.0f, 5000.0f},
    {"slow_release_ms", &HapticsTuning::slow_release_ms, 1.0f, 20000.0f},
    {"onset_range", &HapticsTuning::onset_range, 0.1f, 10.0f},
    {"sustain", &HapticsTuning::sustain, 0.0f, 1.0f},
    {"gate_open_dbfs", &HapticsTuning::gate_open_dbfs, -80.0f, 0.0f},
    {"gate_relative_db", &HapticsTuning::gate_relative_db, -60.0f, 0.0f},
    {"gate_hysteresis_db", &HapticsTuning::gate_hysteresis_db, 0.0f, 24.0f},
    {"gate_hold_ms", &HapticsTuning::gate_hold_ms, 0.0f, 1000.0f},
    {"peak_window_s", &HapticsTuning::peak_window_s, 0.5f, 60.0f},
    // Not 0: an instant gain change is a click.
    {"gate_attack_ms", &HapticsTuning::gate_attack_ms, 0.1f, 100.0f},
    {"gate_release_ms", &HapticsTuning::gate_release_ms, 1.0f, 2000.0f},
    {"beat_min_interval_s", &HapticsTuning::beat_min_interval_s, 0.05f, 5.0f},
    {"beat_max_interval_s", &HapticsTuning::beat_max_interval_s, 0.05f, 5.0f},
    {"beat_tolerance", &HapticsTuning::beat_tolerance, 0.01f, 0.5f},
    {"beat_suppression", &HapticsTuning::beat_suppression, 0.0f, 1.0f},
    {"fatigue_threshold", &HapticsTuning::fatigue_threshold, 0.0f, 1.0f},
    {"fatigue_db", &HapticsTuning::fatigue_db, 0.0f, 24.0f},
    {"fatigue_window_s", &HapticsTuning::fatigue_window_s, 0.5f, 60.0f},
    {"fatigue_attack_s", &HapticsTuning::fatigue_attack_s, 0.05f, 30.0f},
    {"fatigue_release_s", &HapticsTuning::fatigue_release_s, 0.05f, 60.0f},
    {"duck_db", &HapticsTuning::duck_db, 0.0f, 40.0f},
    {"duck_attack_ms", &HapticsTuning::duck_attack_ms, 0.0f, 1000.0f},
    {"duck_release_ms", &HapticsTuning::duck_release_ms, 1.0f, 5000.0f},
    {"pause_fade_ms", &HapticsTuning::pause_fade_ms, 0.0f, 1000.0f},
};

bool apply_tuning(HapticsTuning& t, std::string_view key, std::string_view value) {
    for (const FloatKey& k : kTuningFloats) {
        if (key != k.name) continue;
        if (auto f = parse_float_in(value, k.min, k.max)) t.*k.member = *f;
        return true;
    }
    if (key == "gate" || key == "beat_lock") {
        if (auto b = parse_bool(value)) (key == "gate" ? t.gate : t.beat_lock) = *b;
        return true;
    }
    if (key == "lowpass_order") {
        if (value == "2") t.lowpass_order = 2;
        else if (value == "4") t.lowpass_order = 4;
        return true;
    }
    if (key == "beat_count") {
        if (auto n = parse_uint(value, 8); n && *n >= 2) t.beat_count = *n;
        return true;
    }
    return false;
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
        } else if (key == "wwise_probe") {
            set_bool(c.haptics_wwise_probe);
        } else if (key == "wwise_probe_buses") {
            // Case kept: the log should show the names as written.
            if (auto names = parse_bus_names(value); !names.empty())
                c.haptics_wwise_probe_buses = std::move(names);
        } else {
            apply_tuning(c.haptics, key, value);
        }
    } else if (section == "triggers") {
        if (key == "enabled") set_bool(c.triggers_enabled);
        else if (key == "strength_scale") {
            if (auto f = parse_float(value, 1.0f)) c.trigger_strength_scale = *f;
        } else if (key == "fire_at_break") set_bool(c.actuation.enabled);
        else if (key == "actuation") {
            const std::string v = lower(value);
            if (v == "status") c.actuation.mode = ActuationMode::Status;
            else if (v == "raw") c.actuation.mode = ActuationMode::Raw;
            else if (v == "off") c.actuation.mode = ActuationMode::Off;
        } else if (key == "status_zones") {
            if (auto n = parse_uint(value, 3)) c.actuation.status_zones = *n;
        } else if (key == "zone_width") {
            if (auto f = parse_float_in(value, 1.0f, 128.0f)) c.actuation.zone_width = *f;
        } else if (key == "zone_offset") {
            if (auto f = parse_float_in(value, -128.0f, 128.0f)) c.actuation.zone_offset = *f;
        } else if (key == "feedback_offset") {
            if (auto n = parse_uint(value, 100)) c.actuation.feedback_offset = *n;
        } else if (key == "min_pressed") {
            if (auto n = parse_uint(value, 255)) c.actuation.min_pressed = std::max(*n, 1);
        } else if (key == "pressed_value") {
            const std::string v = lower(value);
            if (v == "scaled") c.actuation.pressed_full = false;
            else if (v == "full") c.actuation.pressed_full = true;
        } else if (key == "max_press_point") {
            if (auto n = parse_uint(value, 255)) c.actuation.max_press_point = *n;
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
        "; Report a trigger as pressed to the game only where the adaptive trigger's\n"
        "; click lets go, so the shot lines up with the click. Off: the game sees the\n"
        "; raw trigger, and fires well before the click.\n"
        "fire_at_break = yes\n"
        "; How the break is found. status: from the controller's own report of the\n"
        "; trigger zone and effect status, with the raw mapping below as the fallback.\n"
        "; raw: the raw mapping only. off: no actuation (same as fire_at_break = no).\n"
        "actuation = status\n"
        "; Status method, for effects without a click (melee): press this many zones\n"
        "; past the first resisting zone, 0 to 3.\n"
        "status_zones = 1\n"
        "; The raw mapping: the pad splits the trigger travel into ten zones, and a\n"
        "; zone's raw value (0 to 255) is zone_offset + zone * zone_width. The default\n"
        "; is a fit measured on one DualSense; `ow2ds_tool trigger-cal` measures yours.\n"
        "zone_width = 36\n"
        "zone_offset = -25\n"
        "; Steady-resistance effects (melee) press this many raw units past their zone\n"
        "; in the raw mapping.\n"
        "feedback_offset = 18\n"
        "; scaled: the pressed value runs from min_pressed to 255 over the rest of the\n"
        "; pull. full: always 255. min_pressed must clear the game's own threshold.\n"
        "pressed_value = scaled\n"
        "min_pressed = 64\n"
        "; A press point is never set above this raw value, so a full pull always fires.\n"
        "max_press_point = 235\n"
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
        "gain = 0.5\n"
        "; Sound above this frequency is not felt, 40 to 1000 Hz.\n"
        "lowpass_hz = 150\n"
        "; Strength of the game's own rumble in the actuators, 0.0 to 2.0.\n"
        "rumble_mix = 1.0\n"
        "; Frequencies that stand in for the heavy and light rumble motors, 20 to 500 Hz.\n"
        "rumble_low_hz = 70\n"
        "rumble_high_hz = 180\n"
        ";\n"
        "; The rest shapes which sounds reach the actuators. Defaults follow the\n"
        "; research in docs/research/haptics.md; install.md explains each key.\n"
        "; gate = off sends a filtered copy of everything, as before (mostly music).\n"
        "gate = on\n"
        "; Filters: high-pass 0 to 200 Hz (0 = off), low-pass order 2 or 4.\n"
        "highpass_hz = 25\n"
        "lowpass_order = 4\n"
        "; Largest share of full scale the sound may use; the rest is for rumble.\n"
        "ceiling = 0.5\n"
        "; Onsets: a fast and a slow level follower; sound passes when the fast one\n"
        "; jumps above the slow one. sustain (0 to 1) is how much steady sound passes.\n"
        "fast_attack_ms = 1\n"
        "fast_release_ms = 80\n"
        "slow_attack_ms = 150\n"
        "slow_release_ms = 1200\n"
        "onset_range = 1\n"
        "sustain = 0\n"
        "; Level gate: shut below this level (dBFS) and below this much under the\n"
        "; recent peak (dB), with hysteresis, hold and smoothing.\n"
        "gate_open_dbfs = -34\n"
        "gate_relative_db = -20\n"
        "gate_hysteresis_db = 6\n"
        "gate_hold_ms = 50\n"
        "peak_window_s = 10\n"
        "gate_attack_ms = 1\n"
        "gate_release_ms = 80\n"
        "; Beat lock: onsets at a steady musical tempo (a kick drum) are held down.\n"
        "beat_lock = on\n"
        "beat_min_interval_s = 0.25\n"
        "beat_max_interval_s = 1.5\n"
        "beat_tolerance = 0.15\n"
        "beat_count = 3\n"
        "beat_suppression = 1\n"
        "; Fatigue: a long strong stretch lowers the sound by fatigue_db.\n"
        "fatigue_threshold = 0.35\n"
        "fatigue_db = 4\n"
        "fatigue_window_s = 10\n"
        "fatigue_attack_s = 1\n"
        "fatigue_release_s = 5\n"
        "; Ducking: the sound drops by duck_db while the game's own rumble plays.\n"
        "duck_db = 9\n"
        "duck_attack_ms = 5\n"
        "duck_release_ms = 150\n"
        "; Fade used by the pipe's haptics pause and resume.\n"
        "pause_fade_ms = 50\n"
        ";\n"
        "; Wwise probe: once the game's sound engine is running, log which of these\n"
        "; mixer buses exist and, once a second, how loud each one is. It changes\n"
        "; nothing you feel or hear; turn it off with wwise_probe = off.\n"
        "wwise_probe = on\n"
        "wwise_probe_buses = MasterAudioBus, New, SFX, BR, BroadcastRouter, VO, Vox, 2DVOX, "
        "3DVOX, 2DV, PlayerHeadset, 3DV, Barks, Chatter, Conversation, LoudSpeaker, RDO, "
        "WorldRadio, Multibands, MusicMB, Verb_wu, Verb, Master Audio Bus, Music, MUS, Weapons, "
        "Weapon, Impacts, Foley, Ambience, AMB, UI\n";
}

}  // namespace ow2ds
