#include "ow2ds/command.h"

#include "ow2ds/trigger_feel_tuning.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace ow2ds {
namespace {

// multivibration is the longest line: verb, side, effect, frequency, 10 amplitudes.
constexpr std::size_t kMaxTokens = 16;

struct Tokens {
    std::array<std::string_view, kMaxTokens> items{};
    std::size_t count = 0;
    std::string_view operator[](std::size_t i) const { return items[i]; }
};

// Single-space split. Empty tokens (leading, trailing or doubled spaces) make the
// line invalid, so the DLL never guesses at sloppy input. A fixed array keeps
// this allocation-free: nothing here may throw inside the game process.
bool tokenize(std::string_view line, Tokens& out) {
    if (line.empty()) return false;
    std::size_t start = 0;
    for (;;) {
        const std::size_t end = line.find(' ', start);
        const std::string_view tok =
            line.substr(start, end == std::string_view::npos ? end : end - start);
        if (tok.empty() || out.count == kMaxTokens) return false;
        out.items[out.count++] = tok;
        if (end == std::string_view::npos) return true;
        start = end + 1;
    }
}

// Plain unsigned decimal: no sign, hex or whitespace, which from_chars/strtol would
// partly accept.
bool parse_uint(std::string_view s, unsigned max, unsigned& out) {
    if (s.empty()) return false;
    unsigned v = 0;
    for (const char c : s) {
        if (c < '0' || c > '9') return false;
        const unsigned d = static_cast<unsigned>(c - '0');
        // Checked before multiplying, otherwise a large max lets the product wrap.
        if (d > max || v > (max - d) / 10) return false;
        v = v * 10 + d;
    }
    out = v;
    return true;
}

bool parse_byte(std::string_view s, unsigned max, std::uint8_t& out) {
    unsigned v = 0;
    if (!parse_uint(s, max, v)) return false;
    out = static_cast<std::uint8_t>(v);
    return true;
}

// Hand-rolled because floating-point std::from_chars is missing from some libc++
// versions and strtod follows the process locale, which a game may have changed.
// Accepts digits with an optional ".digits" part, nothing else.
bool parse_seconds(std::string_view s, float& out) {
    const std::size_t dot = s.find('.');
    const std::string_view whole = s.substr(0, dot);
    if (whole.empty()) return false;
    double v = 0.0;
    for (const char c : whole) {
        if (c < '0' || c > '9') return false;
        v = v * 10.0 + (c - '0');
    }
    if (dot != std::string_view::npos) {
        const std::string_view frac = s.substr(dot + 1);
        if (frac.empty()) return false;
        double scale = 0.1;
        for (const char c : frac) {
            if (c < '0' || c > '9') return false;
            v += (c - '0') * scale;
            scale *= 0.1;
        }
    }
    const float f = static_cast<float>(v);
    if (!std::isfinite(f) || !(f > 0.0f)) return false;
    out = f;
    return true;
}

bool parse_side(std::string_view s, TriggerSide& out) {
    if (s == "left") out = TriggerSide::Left;
    else if (s == "right") out = TriggerSide::Right;
    else if (s == "both") out = TriggerSide::Both;
    else return false;
    return true;
}

bool parse_rgb(const Tokens& t, std::size_t at, Rgb& out) {
    return parse_byte(t[at], 255, out.r) && parse_byte(t[at + 1], 255, out.g) &&
           parse_byte(t[at + 2], 255, out.b);
}

std::optional<TriggerArgs> parse_trigger_args(const Tokens& t) {
    const std::string_view effect = t[2];
    const std::size_t argc = t.count - 3;
    unsigned a = 0, b = 0, c = 0, d = 0;

    if (effect == "off") {
        if (argc != 0) return std::nullopt;
        return TriggerOff{};
    }
    if (effect == "feedback") {
        if (argc != 2 || !parse_uint(t[3], 9, a) || !parse_uint(t[4], 8, b)) return std::nullopt;
        return TriggerFeedback{static_cast<std::uint8_t>(a), static_cast<std::uint8_t>(b)};
    }
    if (effect == "weapon") {
        if (argc != 3 || !parse_uint(t[3], 7, a) || a < 2 || !parse_uint(t[4], 8, b) || b <= a ||
            !parse_uint(t[5], 8, c)) {
            return std::nullopt;
        }
        return TriggerWeapon{static_cast<std::uint8_t>(a), static_cast<std::uint8_t>(b),
                             static_cast<std::uint8_t>(c)};
    }
    if (effect == "vibration") {
        if (argc != 3 || !parse_uint(t[3], 9, a) || !parse_uint(t[4], 8, b) ||
            !parse_uint(t[5], 255, c)) {
            return std::nullopt;
        }
        return TriggerVibration{static_cast<std::uint8_t>(a), static_cast<std::uint8_t>(b),
                                static_cast<std::uint8_t>(c)};
    }
    if (effect == "slope") {
        if (argc != 4 || !parse_uint(t[3], 8, a) || !parse_uint(t[4], 9, b) || b <= a ||
            !parse_uint(t[5], 8, c) || c < 1 || !parse_uint(t[6], 8, d) || d < 1) {
            return std::nullopt;
        }
        return TriggerSlope{static_cast<std::uint8_t>(a), static_cast<std::uint8_t>(b),
                            static_cast<std::uint8_t>(c), static_cast<std::uint8_t>(d)};
    }
    if (effect == "multifeedback") {
        if (argc != 10) return std::nullopt;
        TriggerMultiFeedback r;
        for (std::size_t i = 0; i < 10; ++i) {
            if (!parse_byte(t[3 + i], 8, r.strengths[i])) return std::nullopt;
        }
        return r;
    }
    if (effect == "multivibration") {
        if (argc != 11) return std::nullopt;
        TriggerMultiVibration r;
        if (!parse_byte(t[3], 255, r.frequency)) return std::nullopt;
        for (std::size_t i = 0; i < 10; ++i) {
            if (!parse_byte(t[4 + i], 8, r.amplitudes[i])) return std::nullopt;
        }
        return r;
    }
    return std::nullopt;
}

std::optional<FeelMode> parse_feel_mode(std::string_view s) {
    if (s == "semiautomatic") return FeelMode::SemiAutomatic;
    if (s == "automatic") return FeelMode::Automatic;
    if (s == "burst") return FeelMode::Burst;
    if (s == "charge") return FeelMode::Charge;
    if (s == "burstcharge") return FeelMode::BurstCharge;
    if (s == "melee") return FeelMode::Melee;
    return std::nullopt;
}

std::optional<Command> parse_trigger_feel(const Tokens& t) {
    TriggerSide side{};
    if (t.count < 3 || !parse_side(t[1], side)) return std::nullopt;
    if (t[2] == "off") {
        if (t.count != 3) return std::nullopt;
        return TriggerFeelCommand{side, std::nullopt};
    }
    const auto mode = parse_feel_mode(t[2]);
    // Timing alone (4-6 tokens), or timing and all six per-weapon numbers (12).
    if (!mode || t.count < 4 || (t.count > 6 && t.count != 12)) return std::nullopt;
    unsigned interval = 0, count = 0, charge = 0;
    if (!parse_uint(t[3], feel::kMaxIntervalMs, interval)) return std::nullopt;
    if (t.count > 4 && !parse_uint(t[4], feel::kMaxBurstCount, count)) return std::nullopt;
    if (t.count > 5 && !parse_uint(t[5], feel::kMaxChargeMs, charge)) return std::nullopt;
    FeelSpec spec{*mode, static_cast<std::uint16_t>(interval), static_cast<std::uint8_t>(count),
                  static_cast<std::uint16_t>(charge)};
    if (t.count == 12) {
        unsigned amp = 0, freq = 0, kick = 0, strength = 0, start = 0, end = 0;
        if (!parse_uint(t[6], 8, amp) || !parse_uint(t[7], 255, freq) ||
            !parse_uint(t[8], feel::kMaxKickMs, kick) || !parse_uint(t[9], 8, strength) ||
            !parse_uint(t[10], 9, start) || !parse_uint(t[11], 9, end)) {
            return std::nullopt;
        }
        spec.kick_amplitude = static_cast<std::uint8_t>(amp);
        spec.kick_frequency = static_cast<std::uint8_t>(freq);
        spec.kick_ms = static_cast<std::uint8_t>(kick);
        spec.strength = static_cast<std::uint8_t>(strength);
        spec.break_start = static_cast<std::uint8_t>(start);
        spec.break_end = static_cast<std::uint8_t>(end);
    }
    return TriggerFeelCommand{side, spec};
}

std::optional<Command> parse_lightbar(const Tokens& t) {
    const std::string_view mode = t[1];
    if (mode == "reset") {
        if (t.count != 2) return std::nullopt;
        return LightbarReset{};
    }
    if (mode == "resting") {
        LightbarResting r{};
        if (t.count != 5 || !parse_rgb(t, 2, r.color)) return std::nullopt;
        return r;
    }
    if (mode == "solid") {
        LightbarSolid s{};
        if (t.count != 5 || !parse_rgb(t, 2, s.color)) return std::nullopt;
        return s;
    }
    if (mode == "cycle") {
        LightbarCycle cy{};
        if (t.count != 9 || !parse_rgb(t, 2, cy.first) || !parse_rgb(t, 5, cy.second) ||
            !parse_seconds(t[8], cy.seconds)) {
            return std::nullopt;
        }
        return cy;
    }
    if (mode == "rainbow") {
        LightbarRainbow r{};
        if (t.count != 3 || !parse_seconds(t[2], r.seconds)) return std::nullopt;
        return r;
    }
    return std::nullopt;
}

}  // namespace

std::optional<Command> parse_command(std::string_view line) {
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);

    Tokens t;
    if (!tokenize(line, t)) return std::nullopt;
    const std::string_view verb = t[0];

    if (verb == "hello") {
        unsigned v = 0;
        if (t.count != 2 || !parse_uint(t[1], std::numeric_limits<int>::max(), v)) {
            return std::nullopt;
        }
        return HelloCommand{static_cast<int>(v)};
    }
    if (verb == "trigger") {
        TriggerSide side{};
        if (t.count < 3 || !parse_side(t[1], side)) return std::nullopt;
        auto args = parse_trigger_args(t);
        if (!args) return std::nullopt;
        return TriggerCommand{side, *args};
    }
    if (verb == "triggerfeel") return parse_trigger_feel(t);
    if (verb == "lightbar") {
        if (t.count < 2) return std::nullopt;
        return parse_lightbar(t);
    }
    if (verb == "playerleds") {
        std::uint8_t mask = 0;
        if (t.count != 2 || !parse_byte(t[1], 31, mask)) return std::nullopt;
        return PlayerLedsCommand{mask};
    }
    if (verb == "micled") {
        if (t.count != 2) return std::nullopt;
        if (t[1] == "off") return MicLedCommand{MicLed::Off};
        if (t[1] == "on") return MicLedCommand{MicLed::On};
        if (t[1] == "pulse") return MicLedCommand{MicLed::Pulse};
        return std::nullopt;
    }
    if (verb == "haptics") {
        if (t.count == 2 && t[1] == "pause") return HapticsPauseCommand{true};
        if (t.count == 2 && t[1] == "resume") return HapticsPauseCommand{false};
        unsigned percent = 0;
        if (t.count == 3 && t[1] == "gain" && parse_uint(t[2], 400, percent)) {
            return HapticsGainCommand{static_cast<std::uint16_t>(percent)};
        }
        return std::nullopt;
    }
    if (verb == "reset") {
        if (t.count != 1) return std::nullopt;
        return ResetCommand{};
    }
    return std::nullopt;
}

}  // namespace ow2ds
