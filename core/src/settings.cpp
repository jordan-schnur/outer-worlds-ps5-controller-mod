#include "ow2ds/settings.h"

#include "ow2ds/wwise_probe.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>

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

// Four decimals at most, no trailing zeros, no exponent and no locale.
std::string format_number(double v) {
    if (!std::isfinite(v)) return "0";
    const bool negative = v < 0.0;
    const auto scaled = static_cast<long long>(std::llround(std::fabs(v) * 10000.0));
    const long long whole = scaled / 10000;
    long long frac = scaled % 10000;
    std::string out = (negative && scaled != 0) ? "-" : "";
    out += std::to_string(whole);
    if (frac != 0) {
        std::string digits = std::to_string(frac);
        digits.insert(0, 4 - digits.size(), '0');
        while (!digits.empty() && digits.back() == '0') digits.pop_back();
        out += "." + digits;
    }
    return out;
}

// Accessors for the table. get_if rather than get: a mismatched value is a
// table bug, and a bug must not throw inside the game.
#define OW2DS_BOOL(path)                                                           \
    .read = [](const Config& c) -> SettingValue { return c.path; },                \
    .write = [](Config& c, const SettingValue& v) {                                \
        if (const auto* p = std::get_if<bool>(&v)) c.path = *p;                    \
    }
#define OW2DS_FLOAT(path)                                                          \
    .read = [](const Config& c) -> SettingValue { return c.path; },                \
    .write = [](Config& c, const SettingValue& v) {                                \
        if (const auto* p = std::get_if<float>(&v)) c.path = *p;                   \
    }
#define OW2DS_INT(path)                                                            \
    .read = [](const Config& c) -> SettingValue { return static_cast<int>(c.path); }, \
    .write = [](Config& c, const SettingValue& v) {                                \
        if (const auto* p = std::get_if<int>(&v)) c.path = static_cast<decltype(c.path)>(*p); \
    }
#define OW2DS_COLOR(path)                                                          \
    .read = [](const Config& c) -> SettingValue { return c.path; },                \
    .write = [](Config& c, const SettingValue& v) {                                \
        if (const auto* p = std::get_if<Rgb>(&v)) c.path = *p;                     \
    }
// Choices whose index is the enum's value.
#define OW2DS_ENUM(path, Enum)                                                     \
    .read = [](const Config& c) -> SettingValue { return static_cast<int>(c.path); }, \
    .write = [](Config& c, const SettingValue& v) {                                \
        if (const auto* p = std::get_if<int>(&v)) c.path = static_cast<Enum>(*p);  \
    }

constexpr std::string_view kSlotChoices[] = {"auto", "0", "1", "2", "3"};
constexpr std::string_view kRestingChoices[] = {"game", "custom"};
constexpr std::string_view kActuationChoices[] = {"status", "raw", "off"};
constexpr std::string_view kPressedChoices[] = {"scaled", "full"};
constexpr std::string_view kModeChoices[] = {"audio", "classic", "off"};
constexpr std::string_view kSourceChoices[] = {"process", "endpoint", "none"};
constexpr std::string_view kOrderChoices[] = {"2", "4"};
constexpr std::string_view kDriveChoices[] = {"mix", "buses"};

static_assert(static_cast<int>(HapticsMode::Audio) == 0 && static_cast<int>(HapticsMode::Off) == 2);
static_assert(static_cast<int>(HapticsSource::Process) == 0 &&
              static_cast<int>(HapticsSource::None) == 2);
static_assert(static_cast<int>(HapticsDrive::Mix) == 0 && static_cast<int>(HapticsDrive::Buses) == 1);

using enum SettingType;
constexpr SettingApply Restart = SettingApply::Restart;

// The order here is the order of the default ini, the docs table and the menu.
// Ranges are ours unless the comment in haptics_tuning.h or actuation.h says
// otherwise: wide enough to tune by feel, narrow enough that a typo cannot
// make a filter unstable or a timer meaningless.
const SettingDef kSettings[] = {
    // [general]
    {.section = "general", .key = "enabled", .type = Bool, .default_text = "yes",
     .description = "Set to no to make the DLL pass everything through to the real XInput.",
     .apply = Restart, OW2DS_BOOL(enabled)},
    {.section = "general", .key = "log", .type = Bool, .default_text = "yes",
     .description = "Write ow2ds.log next to the DLL.", .apply = Restart, OW2DS_BOOL(log)},
    {.section = "general", .key = "effects", .type = Bool, .default_text = "yes",
     .description = "Master switch for adaptive trigger effects, rumble and audio haptics: no "
                    "turns all three off at once, whatever their own settings say.",
     OW2DS_BOOL(effects)},

    // [input]
    {.section = "input", .key = "slot", .type = Choice, .choices = kSlotChoices,
     .default_text = "auto", .description = "XInput slot to present the DualSense in.",
     .apply = Restart,
     .read = [](const Config& c) -> SettingValue { return c.slot + 1; },
     .write = [](Config& c, const SettingValue& v) {
         if (const auto* p = std::get_if<int>(&v)) c.slot = *p - 1;
     }},
    {.section = "input", .key = "touchpad_as_back", .type = Bool, .default_text = "yes",
     .description = "Treat the touchpad click as the Back/View button.",
     OW2DS_BOOL(touchpad_as_back)},

    // [rumble]
    {.section = "rumble", .key = "enabled", .type = Bool, .default_text = "yes",
     .description = "Forward the game's vibration to the controller.",
     OW2DS_BOOL(rumble_enabled)},
    {.section = "rumble", .key = "scale", .type = Float, .min = 0, .max = 2, .default_text = "1.0",
     .description = "Multiplier on vibration strength.", OW2DS_FLOAT(rumble_scale)},
    {.section = "rumble", .key = "timeout_seconds", .type = Float, .min = 0, .max = 60,
     .default_text = "0",
     .description = "Stop vibration the game has not refreshed for this many seconds, in case it "
                    "never stops it itself; 0 never times out, as XInput does.",
     OW2DS_FLOAT(rumble_timeout_seconds)},

    // [lightbar]
    {.section = "lightbar", .key = "enabled", .type = Bool, .default_text = "yes",
     .description = "Light the light bar; no keeps it dark (the player LEDs are separate).",
     OW2DS_BOOL(lightbar_enabled)},
    {.section = "lightbar", .key = "brightness", .type = Float, .min = 0, .max = 1,
     .default_text = "1.0",
     .description = "Brightness of every light bar colour, 0 is off and 1 full.",
     OW2DS_FLOAT(lightbar_brightness)},
    {.section = "lightbar", .key = "flashing", .type = Bool, .default_text = "yes",
     .description = "Allow cycling and rainbow light bar states; no shows a cycle's first colour "
                    "steadily and a rainbow as the resting colour.",
     OW2DS_BOOL(lightbar_flashing)},
    {.section = "lightbar", .key = "color", .type = Color, .default_text = "0,0,255",
     .description = "Light bar colour when nothing else is showing (the resting colour), as "
                    "red,green,blue.",
     OW2DS_COLOR(lightbar_color)},
    {.section = "lightbar", .key = "resting", .type = Choice, .choices = kRestingChoices,
     .default_text = "game",
     .description = "Which colour rests on the light bar when no state shows: game uses the "
                    "game's own default colour once the game pack has sent it (else color), custom "
                    "always uses color.",
     .read = [](const Config& c) -> SettingValue { return c.lightbar_resting_custom ? 1 : 0; },
     .write = [](Config& c, const SettingValue& v) {
         if (const auto* p = std::get_if<int>(&v)) c.lightbar_resting_custom = *p == 1;
     }},
    {.section = "lightbar", .key = "player_leds", .type = Int, .min = 0, .max = 31,
     .default_text = "0", .description = "Player indicator LEDs as a bit mask.",
     OW2DS_INT(player_leds)},

    // [triggers]
    {.section = "triggers", .key = "enabled", .type = Bool, .default_text = "yes",
     .description = "Enable adaptive trigger effects.", OW2DS_BOOL(triggers_enabled)},
    {.section = "triggers", .key = "strength_scale", .type = Float, .min = 0, .max = 1,
     .default_text = "1.0", .description = "Multiplier on every trigger effect's strength.",
     OW2DS_FLOAT(trigger_strength_scale)},
    {.section = "triggers", .key = "resistance_scale", .type = Float, .min = 0, .max = 1,
     .default_text = "1.0",
     .description = "Multiplier on resistance effects (weapon clicks, feedback, slopes), on top "
                    "of strength_scale.",
     OW2DS_FLOAT(trigger_resistance_scale)},
    {.section = "triggers", .key = "vibration_scale", .type = Float, .min = 0, .max = 1,
     .default_text = "1.0",
     .description = "Multiplier on trigger vibration effects (automatic fire), on top of "
                    "strength_scale.",
     OW2DS_FLOAT(trigger_vibration_scale)},
    {.section = "triggers", .key = "feel", .type = Bool, .default_text = "yes",
     .description = "Play per-weapon trigger feel (kicks per round, charge ramps) when the game "
                    "pack sends it; no: the game's own trigger effects only. The game pack has its "
                    "own switch, and either one off turns it off.",
     OW2DS_BOOL(trigger_feel)},
    {.section = "triggers", .key = "feel_scale", .type = Float, .min = 0.1, .max = 1,
     .default_text = "1.0",
     .description = "Multiplier on what per-weapon trigger feel plays (kicks, cues, charge "
                    "resistance, and a weapon's own click where the feel table gives one), on top "
                    "of strength_scale. Not resistance_scale or vibration_scale. For the game's "
                    "own effects only, use feel = no.",
     OW2DS_FLOAT(trigger_feel_scale)},
    {.section = "triggers", .key = "fire_at_break", .type = Bool, .default_text = "yes",
     .description = "Tell the game the trigger is pressed only where the adaptive trigger's click "
                    "lets go, so the shot lines up with the click; no: the game sees the raw "
                    "trigger and fires well before the click.",
     OW2DS_BOOL(actuation.enabled)},
    {.section = "triggers", .key = "actuation", .type = Choice, .choices = kActuationChoices,
     .default_text = "status",
     .description = "How the break is found. status: from the controller's own report of the "
                    "trigger zone and effect status, with the raw mapping as the fallback. raw: "
                    "the raw mapping only. off: no actuation.",
     .read = [](const Config& c) -> SettingValue {
         switch (c.actuation.mode) {
             case ActuationMode::Status: return 0;
             case ActuationMode::Raw: return 1;
             case ActuationMode::Off: return 2;
         }
         return 0;
     },
     .write = [](Config& c, const SettingValue& v) {
         if (const auto* p = std::get_if<int>(&v))
             c.actuation.mode = *p == 0 ? ActuationMode::Status
                                : *p == 1 ? ActuationMode::Raw
                                          : ActuationMode::Off;
     }},
    {.section = "triggers", .key = "status_zones", .type = Int, .min = 0, .max = 3,
     .default_text = "1",
     .description = "Status method, effects without a click (melee): press this many zones past "
                    "the first resisting zone.",
     OW2DS_INT(actuation.status_zones)},
    {.section = "triggers", .key = "zone_width", .type = Float, .min = 1, .max = 128,
     .default_text = "36",
     .description = "Raw mapping: raw trigger units (0-255) per adaptive trigger zone. The default "
                    "is a fit measured on one DualSense; ow2ds_tool trigger-cal measures yours.",
     OW2DS_FLOAT(actuation.zone_width)},
    {.section = "triggers", .key = "zone_offset", .type = Float, .min = -128, .max = 128,
     .default_text = "-25",
     .description = "Raw mapping: raw value of the start of zone 0; a zone starts at zone_offset "
                    "+ zone * zone_width.",
     OW2DS_FLOAT(actuation.zone_offset)},
    {.section = "triggers", .key = "feedback_offset", .type = Int, .min = 0, .max = 100,
     .default_text = "18",
     .description = "Raw mapping: steady-resistance effects (melee) report pressed this many raw "
                    "units past their zone.",
     OW2DS_INT(actuation.feedback_offset)},
    {.section = "triggers", .key = "pressed_value", .type = Choice, .choices = kPressedChoices,
     .default_text = "scaled",
     .description = "scaled: once pressed, the game sees min_pressed rising to 255 over the rest "
                    "of the pull. full: always 255.",
     .read = [](const Config& c) -> SettingValue { return c.actuation.pressed_full ? 1 : 0; },
     .write = [](Config& c, const SettingValue& v) {
         if (const auto* p = std::get_if<int>(&v)) c.actuation.pressed_full = *p == 1;
     }},
    {.section = "triggers", .key = "min_pressed", .type = Int, .min = 0, .max = 255,
     .default_text = "64",
     .description = "The smallest value the game sees while pressed (0 is read as 1); keep it "
                    "above the game's own threshold (XInput's conventional one is 30).",
     .read = [](const Config& c) -> SettingValue { return c.actuation.min_pressed; },
     .write = [](Config& c, const SettingValue& v) {
         if (const auto* p = std::get_if<int>(&v)) c.actuation.min_pressed = std::max(*p, 1);
     }},
    {.section = "triggers", .key = "max_press_point", .type = Int, .min = 0, .max = 255,
     .default_text = "235",
     .description = "No press point is set above this raw value, so a full pull always fires.",
     OW2DS_INT(actuation.max_press_point)},

    // [haptics]
    {.section = "haptics", .key = "mode", .type = Choice, .choices = kModeChoices,
     .default_text = "audio",
     .description = "audio: the actuators play the game's low-frequency sound plus its rumble. "
                    "classic: emulated rumble motors only. off: no rumble at all.",
     .apply = Restart, OW2DS_ENUM(haptics_mode, HapticsMode)},
    {.section = "haptics", .key = "source", .type = Choice, .choices = kSourceChoices,
     .default_text = "process",
     .description = "Where the sound comes from in audio mode: process (this game only; falls back "
                    "to endpoint by itself), endpoint (everything on the default output device), "
                    "or none (rumble only).",
     .apply = Restart, OW2DS_ENUM(haptics_source, HapticsSource)},
    {.section = "haptics", .key = "gain", .type = Float, .min = 0, .max = 4, .default_text = "0.5",
     .description = "Strength of the sound in the actuators.", OW2DS_FLOAT(haptics_gain)},
    {.section = "haptics", .key = "lowpass_hz", .type = Float, .min = 40, .max = 1000,
     .default_text = "150", .description = "Sound above this frequency is not felt.",
     .apply = Restart, OW2DS_FLOAT(haptics_lowpass_hz)},
    {.section = "haptics", .key = "rumble_mix", .type = Float, .min = 0, .max = 2,
     .default_text = "1.0",
     .description = "Strength of the game's own rumble in the actuators in audio mode.",
     .apply = Restart, OW2DS_FLOAT(haptics_rumble_mix)},
    {.section = "haptics", .key = "rumble_low_hz", .type = Float, .min = 20, .max = 500,
     .default_text = "70",
     .description = "Frequency standing in for the heavy rumble motor in audio mode.",
     .apply = Restart, OW2DS_FLOAT(haptics_rumble_low_hz)},
    {.section = "haptics", .key = "rumble_high_hz", .type = Float, .min = 20, .max = 500,
     .default_text = "180",
     .description = "Frequency standing in for the light rumble motor in audio mode.",
     .apply = Restart, OW2DS_FLOAT(haptics_rumble_high_hz)},
    {.section = "haptics", .key = "ring_ms", .type = Float, .min = 16, .max = 64,
     .default_text = "32",
     .description = "How much of the game's sound may wait for the controller, in ms. Lower "
                    "feels sooner; too low and the haptics drop out now and then.",
     .apply = Restart, OW2DS_FLOAT(haptics_ring_ms)},
    {.section = "haptics", .key = "gate", .type = Bool, .default_text = "on",
     .description = "off sends a filtered copy of all sound (mostly music), without the onset "
                    "gate, beat lock, fatigue limit or ducking.",
     .apply = Restart,
     .ini_heading = ";\n; The rest shapes which sounds reach the actuators. Defaults follow the\n"
                    "; research in docs/research/haptics.md; install.md explains each key.\n",
     OW2DS_BOOL(haptics.gate)},
    {.section = "haptics", .key = "highpass_hz", .type = Float, .min = 0, .max = 200,
     .default_text = "25", .description = "Removes sub-audible thump below this; 0 is off.",
     .apply = Restart, OW2DS_FLOAT(haptics.highpass_hz)},
    {.section = "haptics", .key = "lowpass_order", .type = Choice, .choices = kOrderChoices,
     .default_text = "4", .description = "Steepness of the low-pass filter.", .apply = Restart,
     .read = [](const Config& c) -> SettingValue { return c.haptics.lowpass_order == 2 ? 0 : 1; },
     .write = [](Config& c, const SettingValue& v) {
         if (const auto* p = std::get_if<int>(&v)) c.haptics.lowpass_order = *p == 0 ? 2 : 4;
     }},
    {.section = "haptics", .key = "ceiling", .type = Float, .min = 0.05, .max = 1,
     .default_text = "0.5",
     .description = "Largest share of full strength the sound may use; the rest is kept for the "
                    "game's rumble. Not applied with gate = off.",
     .apply = Restart, OW2DS_FLOAT(haptics.ceiling)},
    {.section = "haptics", .key = "fast_attack_ms", .type = Float, .min = 0, .max = 100,
     .default_text = "1", .description = "Attack of the fast level follower that spots onsets.",
     .apply = Restart, OW2DS_FLOAT(haptics.fast_attack_ms)},
    {.section = "haptics", .key = "fast_release_ms", .type = Float, .min = 1, .max = 2000,
     .default_text = "80", .description = "Release of the fast level follower.", .apply = Restart,
     OW2DS_FLOAT(haptics.fast_release_ms)},
    {.section = "haptics", .key = "slow_attack_ms", .type = Float, .min = 1, .max = 5000,
     .default_text = "150",
     .description = "Attack of the slow level follower that steady sound is measured against.",
     .apply = Restart, OW2DS_FLOAT(haptics.slow_attack_ms)},
    {.section = "haptics", .key = "slow_release_ms", .type = Float, .min = 1, .max = 20000,
     .default_text = "1200", .description = "Release of the slow level follower.",
     .apply = Restart, OW2DS_FLOAT(haptics.slow_release_ms)},
    {.section = "haptics", .key = "onset_range", .type = Float, .min = 0.1, .max = 10,
     .default_text = "1",
     .description = "How sharp a jump must be to pass in full: larger needs a bigger jump.",
     .apply = Restart, OW2DS_FLOAT(haptics.onset_range)},
    {.section = "haptics", .key = "sustain", .type = Float, .min = 0, .max = 1,
     .default_text = "0",
     .description = "How much steady sound passes; raise it to feel engines and rain.",
     .apply = Restart, OW2DS_FLOAT(haptics.sustain)},
    {.section = "haptics", .key = "gate_open_dbfs", .type = Float, .min = -80, .max = 0,
     .default_text = "-34", .description = "Quieter sound (dBFS) never passes.", .apply = Restart,
     OW2DS_FLOAT(haptics.gate_open_dbfs)},
    {.section = "haptics", .key = "gate_relative_db", .type = Float, .min = -60, .max = 0,
     .default_text = "-20", .description = "Sound this many dB under the recent peak never passes.",
     .apply = Restart, OW2DS_FLOAT(haptics.gate_relative_db)},
    {.section = "haptics", .key = "gate_hysteresis_db", .type = Float, .min = 0, .max = 24,
     .default_text = "6", .description = "How far under the threshold the gate shuts, in dB.",
     .apply = Restart, OW2DS_FLOAT(haptics.gate_hysteresis_db)},
    {.section = "haptics", .key = "gate_hold_ms", .type = Float, .min = 0, .max = 1000,
     .default_text = "50", .description = "How long the gate holds open before it shuts.",
     .apply = Restart, OW2DS_FLOAT(haptics.gate_hold_ms)},
    {.section = "haptics", .key = "peak_window_s", .type = Float, .min = 0.5, .max = 60,
     .default_text = "10",
     .description = "How slowly the recent peak used by gate_relative_db falls (a time constant "
                    "in seconds).",
     .apply = Restart, OW2DS_FLOAT(haptics.peak_window_s)},
    // Not 0: an instant gain change is a click.
    {.section = "haptics", .key = "gate_attack_ms", .type = Float, .min = 0.1, .max = 100,
     .default_text = "1", .description = "Smoothing of the gate opening, so it never clicks.",
     .apply = Restart, OW2DS_FLOAT(haptics.gate_attack_ms)},
    {.section = "haptics", .key = "gate_release_ms", .type = Float, .min = 1, .max = 2000,
     .default_text = "80", .description = "Smoothing of the gate closing.", .apply = Restart,
     OW2DS_FLOAT(haptics.gate_release_ms)},
    {.section = "haptics", .key = "beat_lock", .type = Bool, .default_text = "on",
     .description = "Hold down hits that repeat at a steady musical tempo, such as a kick drum.",
     .apply = Restart, OW2DS_BOOL(haptics.beat_lock)},
    {.section = "haptics", .key = "beat_min_interval_s", .type = Float, .min = 0.05, .max = 5,
     .default_text = "0.25",
     .description = "Shortest beat treated as music (0.25 s is 240 a minute); faster repeats, "
                    "such as automatic fire, pass.",
     .apply = Restart, OW2DS_FLOAT(haptics.beat_min_interval_s)},
    {.section = "haptics", .key = "beat_max_interval_s", .type = Float, .min = 0.05, .max = 5,
     .default_text = "1.5", .description = "Longest beat treated as music (1.5 s is 40 a minute).",
     .apply = Restart, OW2DS_FLOAT(haptics.beat_max_interval_s)},
    {.section = "haptics", .key = "beat_tolerance", .type = Float, .min = 0.01, .max = 0.5,
     .default_text = "0.15", .description = "How regular the intervals must be to lock a beat.",
     .apply = Restart, OW2DS_FLOAT(haptics.beat_tolerance)},
    {.section = "haptics", .key = "beat_count", .type = Int, .min = 2, .max = 8,
     .default_text = "3", .description = "How many regular intervals lock a beat.",
     .apply = Restart, OW2DS_INT(haptics.beat_count)},
    {.section = "haptics", .key = "beat_suppression", .type = Float, .min = 0, .max = 1,
     .default_text = "1", .description = "How much of a locked beat is removed.", .apply = Restart,
     OW2DS_FLOAT(haptics.beat_suppression)},
    {.section = "haptics", .key = "fatigue_threshold", .type = Float, .min = 0, .max = 1,
     .default_text = "0.35",
     .description = "After a long strong stretch (the average over fatigue_window_s above this "
                    "share of ceiling) the sound drops by fatigue_db.",
     .apply = Restart, OW2DS_FLOAT(haptics.fatigue_threshold)},
    {.section = "haptics", .key = "fatigue_db", .type = Float, .min = 0, .max = 24,
     .default_text = "4", .description = "How far the fatigue limiter lowers the sound, in dB.",
     .apply = Restart, OW2DS_FLOAT(haptics.fatigue_db)},
    {.section = "haptics", .key = "fatigue_window_s", .type = Float, .min = 0.5, .max = 60,
     .default_text = "10", .description = "The fatigue limiter's averaging window.",
     .apply = Restart, OW2DS_FLOAT(haptics.fatigue_window_s)},
    {.section = "haptics", .key = "fatigue_attack_s", .type = Float, .min = 0.05, .max = 30,
     .default_text = "1", .description = "How fast the fatigue limiter lowers the sound.",
     .apply = Restart, OW2DS_FLOAT(haptics.fatigue_attack_s)},
    {.section = "haptics", .key = "fatigue_release_s", .type = Float, .min = 0.05, .max = 60,
     .default_text = "5", .description = "How fast the fatigue limiter recovers.",
     .apply = Restart, OW2DS_FLOAT(haptics.fatigue_release_s)},
    {.section = "haptics", .key = "duck_db", .type = Float, .min = 0, .max = 40,
     .default_text = "9", .description = "While the game's own rumble plays, the sound drops by "
                                         "this many dB.",
     .apply = Restart, OW2DS_FLOAT(haptics.duck_db)},
    {.section = "haptics", .key = "duck_attack_ms", .type = Float, .min = 0, .max = 1000,
     .default_text = "5", .description = "How fast the ducking starts.", .apply = Restart,
     OW2DS_FLOAT(haptics.duck_attack_ms)},
    {.section = "haptics", .key = "duck_release_ms", .type = Float, .min = 1, .max = 5000,
     .default_text = "150", .description = "How fast the ducking ends.", .apply = Restart,
     OW2DS_FLOAT(haptics.duck_release_ms)},
    {.section = "haptics", .key = "pause_fade_ms", .type = Float, .min = 0, .max = 1000,
     .default_text = "50",
     .description = "Fade for the pipe's haptics pause and resume, and for the effects switch.",
     .apply = Restart, OW2DS_FLOAT(haptics.pause_fade_ms)},
    {.section = "haptics", .key = "wwise_probe", .type = Bool, .default_text = "on",
     .description = "Log which of the game's Wwise mixer buses exist and how loud each is (MSVC "
                    "build only, once a DualSense is connected). It only measures.",
     .apply = Restart,
     .ini_heading = ";\n; Wwise probe: once the game's sound engine is running, log which of these\n"
                    "; mixer buses exist and, once a second, how loud each one is.\n",
     OW2DS_BOOL(haptics_wwise_probe)},
    {.section = "haptics", .key = "wwise_probe_buses", .type = List,
     .default_text = "MasterAudioBus, New, SFX, BR, BroadcastRouter, VO, Vox, 2DVOX, 3DVOX, 2DV, "
                     "PlayerHeadset, 3DV, Barks, Chatter, Conversation, LoudSpeaker, RDO, "
                     "WorldRadio, Multibands, MusicMB, Verb_wu, Verb, Master Audio Bus, Music, "
                     "MUS, Weapons, Weapon, Impacts, Foley, Ambience, AMB, UI",
     .description = "Comma-separated bus names for the Wwise probe to try, at most 48.",
     .apply = Restart,
     .read = [](const Config& c) -> SettingValue { return c.haptics_wwise_probe_buses; },
     .write = [](Config& c, const SettingValue& v) {
         if (const auto* p = std::get_if<std::vector<std::string>>(&v))
             c.haptics_wwise_probe_buses = *p;
     }},
    {.section = "haptics", .key = "drive", .type = Choice, .choices = kDriveChoices,
     .default_text = "mix",
     .description = "mix: the actuators follow the game's whole sound, gated. buses: the same "
                    "sound, let through only while the chosen Wwise buses carry a large share of "
                    "it, so music and voice stay out (MSVC build only; falls back to mix).",
     .apply = Restart,
     .ini_heading = ";\n; Which sounds drive the actuators, chosen by the game's own mixer buses.\n",
     OW2DS_ENUM(haptics_drive, HapticsDrive)},
    {.section = "haptics", .key = "drive_buses", .type = List, .default_text = "SFX, Impacts",
     .description = "With drive = buses: the Wwise buses whose sound is felt, at most 8.",
     .apply = Restart,
     .read = [](const Config& c) -> SettingValue { return c.haptics_drive_buses; },
     .write = [](Config& c, const SettingValue& v) {
         if (const auto* p = std::get_if<std::vector<std::string>>(&v)) c.haptics_drive_buses = *p;
     }},
    {.section = "haptics", .key = "drive_share_floor", .type = Float, .min = 0, .max = 1,
     .default_text = "0.15",
     .description = "With drive = buses: at or under this share of the game's mix, nothing is "
                    "felt.",
     .apply = Restart, OW2DS_FLOAT(haptics_bus_drive.share_floor)},
    {.section = "haptics", .key = "drive_share_full", .type = Float, .min = 0, .max = 1,
     .default_text = "0.5",
     .description = "With drive = buses: at or over this share of the game's mix, the sound is "
                    "felt in full.",
     .apply = Restart, OW2DS_FLOAT(haptics_bus_drive.share_full)},
    {.section = "haptics", .key = "drive_attack_ms", .type = Float, .min = 0, .max = 100,
     .default_text = "2", .description = "With drive = buses: how fast the sound is let through.",
     .apply = Restart, OW2DS_FLOAT(haptics_bus_drive.attack_ms)},
    {.section = "haptics", .key = "drive_release_ms", .type = Float, .min = 10, .max = 2000,
     .default_text = "120",
     .description = "With drive = buses: how fast it is shut off again.",
     .apply = Restart, OW2DS_FLOAT(haptics_bus_drive.release_ms)},
    {.section = "haptics", .key = "ui_ticks", .type = Bool, .default_text = "on",
     .description = "With drive = buses: a light tick for each menu sound on the game's UI bus, "
                    "felt in menus and while paused.",
     .apply = Restart, OW2DS_BOOL(haptics_ui_ticks.enabled)},
    {.section = "haptics", .key = "ui_tick_gain", .type = Float, .min = 0, .max = 1,
     .default_text = "0.25", .description = "Strength of the menu tick.", .apply = Restart,
     OW2DS_FLOAT(haptics_ui_ticks.gain)},
    {.section = "haptics", .key = "ui_tick_threshold", .type = Float, .min = 0, .max = 1,
     .default_text = "0.05",
     .description = "A UI sound quieter than this (peak, 0 to 1) does not tick.",
     .apply = Restart, OW2DS_FLOAT(haptics_ui_ticks.threshold)},
    {.section = "haptics", .key = "ui_tick_rise_db", .type = Float, .min = 0, .max = 30,
     .default_text = "9",
     .description = "How far a UI sound must rise above the UI bus's recent level to tick; "
                    "keeps menu music and ambience out.",
     .apply = Restart, OW2DS_FLOAT(haptics_ui_ticks.rise_db)},
    {.section = "haptics", .key = "shot_kick", .type = Bool, .default_text = "on",
     .description = "In audio mode, a kick in the actuators the moment the fire trigger's click "
                    "breaks, for guns with a triggerfeel line; the shot's own sound is held down "
                    "meanwhile so it is not felt twice.",
     .ini_heading = ";\n; The player's own shot, felt from the trigger rather than from the sound.\n",
     OW2DS_BOOL(haptics_shot_kick.enabled)},
    {.section = "haptics", .key = "shot_kick_gain", .type = Float, .min = 0, .max = 1,
     .default_text = "0.8", .description = "Strength of the hardest weapon's kick.",
     OW2DS_FLOAT(haptics_shot_kick.gain)},
    {.section = "haptics", .key = "shot_kick_floor", .type = Float, .min = 0, .max = 1,
     .default_text = "0.6",
     .description = "Share of shot_kick_gain every kick gets, however light the weapon; the "
                    "rest follows the weapon's own strength.",
     OW2DS_FLOAT(haptics_shot_kick.floor)},
    {.section = "haptics", .key = "shot_kick_min_hz", .type = Float, .min = 20, .max = 300,
     .default_text = "20",
     .description = "A weapon's kick below this frequency (Hz) plays at it instead.",
     OW2DS_FLOAT(haptics_shot_kick.min_hz)},
    {.section = "haptics", .key = "shot_kick_duck_ms", .type = Float, .min = 0, .max = 1000,
     .default_text = "200",
     .description = "How long after a kick the game's sound stays held down.",
     OW2DS_FLOAT(haptics_shot_kick.duck_tail_ms)},
    {.section = "haptics", .key = "shot_kick_duck_db", .type = Float, .min = 0, .max = 60,
     .default_text = "60",
     .description = "How far the game's sound drops around a kick, in dB; 60 silences it. "
                    "Needs gate = on.",
     OW2DS_FLOAT(haptics_shot_kick.duck_db)},
    {.section = "haptics", .key = "shot_kick_rumble_duck_db", .type = Float, .min = 0, .max = 60,
     .default_text = "60",
     .description = "How far the game's own rumble drops around a kick, in dB; 0 leaves it, "
                    "60 silences it.",
     OW2DS_FLOAT(haptics_shot_kick.rumble_duck_db)},

    // [game]: the running game's own toggles, sent by its game pack; never in the ini.
    {.section = "game", .key = "rumble", .type = Bool, .default_text = "yes",
     .description = "The game's own vibration setting, as mirrored by the game pack; no silences "
                    "rumble and audio haptics. Not saved.",
     .persisted = false, OW2DS_BOOL(game_rumble)},
    {.section = "game", .key = "adaptive_triggers", .type = Bool, .default_text = "yes",
     .description = "The game's own adaptive trigger setting, as mirrored by the game pack; no "
                    "releases the triggers. Not saved.",
     .persisted = false, OW2DS_BOOL(game_triggers)},
    {.section = "game", .key = "lightbar", .type = Bool, .default_text = "yes",
     .description = "The game's own light bar setting, as mirrored by the game pack; no keeps the "
                    "light bar dark. Not saved.",
     .persisted = false, OW2DS_BOOL(game_lightbar)},
};

#undef OW2DS_BOOL
#undef OW2DS_FLOAT
#undef OW2DS_INT
#undef OW2DS_COLOR
#undef OW2DS_ENUM

bool same_value(const SettingValue& a, const SettingValue& b) { return a == b; }

}  // namespace

std::span<const SettingDef> all_settings() { return kSettings; }

const SettingDef* find_setting(std::string_view section, std::string_view key) {
    const std::string s = lower(trim(section));
    const std::string k = lower(trim(key));
    for (const SettingDef& d : kSettings)
        if (d.section == s && d.key == k) return &d;
    return nullptr;
}

const SettingDef* find_setting(std::string_view id) {
    const std::size_t dot = id.find('.');
    if (dot == std::string_view::npos) return nullptr;
    return find_setting(id.substr(0, dot), id.substr(dot + 1));
}

std::string setting_id(const SettingDef& def) {
    return std::string(def.section) + "." + std::string(def.key);
}

std::string setting_range_text(const SettingDef& def) {
    switch (def.type) {
        case Bool: return "yes or no";
        case Int:
        case Float: return format_number(def.min) + " to " + format_number(def.max);
        case Choice: {
            std::string out;
            for (std::size_t i = 0; i < def.choices.size(); ++i) {
                if (i > 0) out += i + 1 == def.choices.size() ? " or " : ", ";
                out += def.choices[i];
            }
            return out;
        }
        case Color: return "red,green,blue, each 0 to 255";
        case List: return "comma-separated names";
    }
    return {};
}

std::optional<SettingValue> parse_setting(const SettingDef& def, std::string_view text,
                                          std::string* why) {
    text = trim(text);
    const auto fail = [&](const char* expected) -> std::optional<SettingValue> {
        if (why != nullptr) *why = std::string(expected) + setting_range_text(def);
        return std::nullopt;
    };
    switch (def.type) {
        case Bool:
            if (auto b = parse_bool(text)) return SettingValue{*b};
            return fail("expected ");
        case Int:
            if (auto n = parse_uint(text, static_cast<int>(def.max)); n && *n >= def.min)
                return SettingValue{*n};
            return fail("expected a whole number from ");
        case Float:
            if (auto f = parse_float_in(text, static_cast<float>(def.min),
                                        static_cast<float>(def.max)))
                return SettingValue{*f};
            return fail("expected a number from ");
        case Choice: {
            const std::string v = lower(text);
            for (std::size_t i = 0; i < def.choices.size(); ++i)
                if (def.choices[i] == v) return SettingValue{static_cast<int>(i)};
            return fail("expected ");
        }
        case Color:
            if (auto rgb = parse_rgb(text)) return SettingValue{*rgb};
            return fail("expected ");
        case List:
            // Case kept: the log should show the names as written.
            if (auto names = parse_bus_names(text); !names.empty()) return SettingValue{names};
            return fail("expected ");
    }
    return fail("expected ");
}

std::string format_setting(const SettingDef& def, const SettingValue& value) {
    switch (def.type) {
        case Bool:
            if (const auto* b = std::get_if<bool>(&value)) return *b ? "yes" : "no";
            break;
        case Int:
            if (const auto* n = std::get_if<int>(&value)) return std::to_string(*n);
            break;
        case Float:
            if (const auto* f = std::get_if<float>(&value)) return format_number(*f);
            break;
        case Choice:
            if (const auto* i = std::get_if<int>(&value);
                i && *i >= 0 && static_cast<std::size_t>(*i) < def.choices.size())
                return std::string(def.choices[static_cast<std::size_t>(*i)]);
            break;
        case Color:
            if (const auto* c = std::get_if<Rgb>(&value))
                return std::to_string(c->r) + "," + std::to_string(c->g) + "," +
                       std::to_string(c->b);
            break;
        case List:
            if (const auto* names = std::get_if<std::vector<std::string>>(&value)) {
                std::string out;
                for (const std::string& n : *names) out += (out.empty() ? "" : ", ") + n;
                return out;
            }
            break;
    }
    return {};
}

std::string setting_text(const SettingDef& def, const Config& config) {
    return format_setting(def, def.read(config));
}

bool assign_setting(Config& config, const SettingDef& def, std::string_view text,
                    std::string* why) {
    const auto v = parse_setting(def, text, why);
    if (!v) return false;
    def.write(config, *v);
    return true;
}

bool assign_setting(Config& config, std::string_view id, std::string_view text,
                    std::string* why) {
    const SettingDef* def = find_setting(id);
    if (def == nullptr) {
        if (why != nullptr) *why = "unknown setting " + std::string(id);
        return false;
    }
    return assign_setting(config, *def, text, why);
}

std::optional<SettingValue> step_setting(const SettingDef& def, const SettingValue& value,
                                         int direction) {
    const int dir = direction < 0 ? -1 : 1;
    switch (def.type) {
        case Bool:
            if (const auto* b = std::get_if<bool>(&value)) return SettingValue{!*b};
            return std::nullopt;
        case Choice:
            if (const auto* i = std::get_if<int>(&value)) {
                const int n = static_cast<int>(def.choices.size());
                if (n == 0) return std::nullopt;
                return SettingValue{((*i + dir) % n + n) % n};
            }
            return std::nullopt;
        case Int:
            if (const auto* i = std::get_if<int>(&value))
                return SettingValue{std::clamp(*i + dir, static_cast<int>(def.min),
                                               static_cast<int>(def.max))};
            return std::nullopt;
        case Float:
            if (const auto* f = std::get_if<float>(&value)) {
                // About twenty steps across the range, on a round number.
                const double span = def.max - def.min;
                const double step = span <= 1.0 ? 0.05 : span <= 4.0 ? 0.1 : span <= 20.0 ? 0.5
                                  : span <= 200.0 ? 5.0 : span <= 2000.0 ? 10.0 : 100.0;
                double next = std::round((*f + dir * step) / step) * step;
                next = std::clamp(next, def.min, def.max);
                return SettingValue{static_cast<float>(next)};
            }
            return std::nullopt;
        case Color:
        case List: return std::nullopt;
    }
    return std::nullopt;
}

std::vector<const SettingDef*> changed_settings(const Config& before, const Config& after) {
    std::vector<const SettingDef*> out;
    for (const SettingDef& d : kSettings)
        if (!same_value(d.read(before), d.read(after))) out.push_back(&d);
    return out;
}

namespace {

// One ini line split into the parts a rewrite keeps.
struct IniLine {
    std::string_view section;  // set for a [section] line
    bool is_section = false;
    std::string_view key;      // trimmed, empty when not a key line
    std::size_t value_begin = 0;  // offsets into the line, for a key line
    std::size_t value_end = 0;
};

IniLine split_line(std::string_view line) {
    IniLine out;
    // No value in this format contains ';' or '#', so a trailing comment can
    // be cut at the first one.
    const std::size_t comment = line.find_first_of(";#");
    const std::string_view body = line.substr(0, comment);
    const std::string_view t = trim(body);
    if (t.empty()) return out;
    if (t.front() == '[') {
        out.is_section = true;
        if (t.back() == ']') out.section = trim(t.substr(1, t.size() - 2));
        return out;
    }
    const std::size_t eq = body.find('=');
    if (eq == std::string_view::npos) return out;
    out.key = trim(body.substr(0, eq));
    std::size_t b = eq + 1;
    while (b < body.size() && is_space(body[b])) ++b;
    std::size_t e = body.size();
    while (e > b && is_space(body[e - 1])) --e;
    out.value_begin = b;
    out.value_end = e;
    return out;
}

template <typename F>
void for_each_line(std::string_view text, F&& f) {
    int number = 0;
    while (!text.empty()) {
        const std::size_t nl = text.find('\n');
        std::string_view line = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        ++number;
        f(line, number, nl != std::string_view::npos);
    }
}

std::string ini_entry(const SettingDef& d, std::string_view value, std::string_view eol) {
    std::string out;
    for_each_line(d.ini_heading, [&](std::string_view l, int, bool) {
        out += l;
        out += eol;
    });
    out += "; ";
    out += d.description;
    out += " (";
    out += setting_range_text(d);
    out += ")";
    out += eol;
    out += d.key;
    out += " = ";
    out += value;
    out += eol;
    return out;
}

std::vector<std::string_view> sections_in_order() {
    std::vector<std::string_view> out;
    for (const SettingDef& d : kSettings)
        if (d.persisted && std::find(out.begin(), out.end(), d.section) == out.end())
            out.push_back(d.section);
    return out;
}

}  // namespace

Config parse_config(std::string_view text) {
    Config config;
    std::string section;
    for_each_line(text, [&](std::string_view raw, int, bool) {
        const IniLine l = split_line(raw);
        if (l.is_section) {
            section = lower(l.section);
            return;
        }
        if (l.key.empty()) return;
        const SettingDef* d = find_setting(section, l.key);
        if (d == nullptr || !d->persisted) return;
        assign_setting(config, *d, raw.substr(l.value_begin, l.value_end - l.value_begin));
    });
    return config;
}

std::vector<ConfigProblem> validate_config_text(std::string_view text) {
    std::vector<ConfigProblem> out;
    std::string section;
    bool section_known = false;
    for_each_line(text, [&](std::string_view raw, int number, bool) {
        const IniLine l = split_line(raw);
        if (l.is_section) {
            section = lower(l.section);
            section_known = false;
            for (const SettingDef& d : kSettings) section_known = section_known || d.section == section;
            return;
        }
        if (l.key.empty()) return;
        if (!section_known) {
            out.push_back({number, "unknown section [" + section + "]; its keys are ignored"});
            return;
        }
        const SettingDef* d = find_setting(section, l.key);
        if (d == nullptr) {
            out.push_back({number, "unknown key " + section + "." + lower(l.key) + "; ignored"});
            return;
        }
        if (!d->persisted) {
            out.push_back({number, setting_id(*d) + " is set by the game pack and is not read from "
                                                    "the file; ignored"});
            return;
        }
        std::string why;
        if (!parse_setting(*d, raw.substr(l.value_begin, l.value_end - l.value_begin), &why))
            out.push_back({number, setting_id(*d) + ": " + why + "; the default " +
                                       std::string(d->default_text) + " is used"});
    });
    return out;
}

std::string update_ini_text(std::string_view text, const Config& config) {
    return update_ini_text(text, config, {});
}

std::string setting_number_text(double value) { return format_number(value); }

std::optional<double> parse_setting_number(std::string_view text) {
    const auto f = parse_float_in(trim(text), -1e7f, 1e7f);
    if (!f) return std::nullopt;
    return static_cast<double>(*f);
}

std::optional<std::string> ini_value(std::string_view text, std::string_view section,
                                     std::string_view key) {
    std::optional<std::string> out;
    std::string current;
    const std::string want_section = lower(section);
    const std::string want_key = lower(key);
    for_each_line(text, [&](std::string_view raw, int, bool) {
        const IniLine l = split_line(raw);
        if (l.is_section) {
            current = lower(l.section);
            return;
        }
        if (l.key.empty() || current != want_section || lower(l.key) != want_key) return;
        std::string_view v = raw.substr(l.value_begin, l.value_end - l.value_begin);
        if (!v.empty() && v.back() == '\r') v.remove_suffix(1);
        out = std::string(trim(v));
    });
    return out;
}

std::string update_ini_text(std::string_view text, const Config& config,
                            std::span<const IniValue> extra) {
    const std::string_view eol = text.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";
    std::vector<const SettingDef*> written;
    std::vector<std::size_t> extra_written;  // indexes into `extra`
    // Where each section's last key or header line ends in `out`, for inserts.
    std::vector<std::pair<std::string, std::size_t>> section_end;
    std::string out;
    std::string section;
    bool in_any_section = false;
    std::optional<std::size_t> pending;  // end of a comment run not yet placed
    for_each_line(text, [&](std::string_view raw, int, bool had_newline) {
        const IniLine l = split_line(raw);
        std::string line(raw);
        if (l.is_section) {
            section = lower(l.section);
            in_any_section = true;
        } else if (!l.key.empty()) {
            const SettingDef* d = find_setting(section, l.key);
            if (d != nullptr && d->persisted) {
                line.replace(l.value_begin, l.value_end - l.value_begin, setting_text(*d, config));
                written.push_back(d);
            } else if (d == nullptr) {
                const std::string key = lower(l.key);
                for (std::size_t i = 0; i < extra.size(); ++i) {
                    if (lower(extra[i].section) != section || lower(extra[i].key) != key) continue;
                    line.replace(l.value_begin, l.value_end - l.value_begin, extra[i].value);
                    extra_written.push_back(i);
                }
            }
        }
        out += line;
        if (had_newline) out += '\n';
        if (!in_any_section) return;
        auto commit = [&](std::size_t at) {
            auto it = std::find_if(section_end.begin(), section_end.end(),
                                   [&](const auto& p) { return p.first == section; });
            if (it == section_end.end()) section_end.emplace_back(section, at);
            else it->second = at;
        };
        if (trim(raw).empty()) {
            // A blank line closes a run of comments: they belong here.
            if (pending) commit(*pending);
            pending.reset();
            return;
        }
        if (!had_newline) out += eol;  // inserts must start on a fresh line
        if (l.is_section || !l.key.empty()) {
            commit(out.size());
            pending.reset();
        } else {
            // A comment: it may describe the next header instead, so it is
            // only counted once a key, a blank line or the end follows it.
            pending = out.size();
        }
    });
    if (pending) {
        auto it = std::find_if(section_end.begin(), section_end.end(),
                               [&](const auto& p) { return p.first == section; });
        if (it == section_end.end()) section_end.emplace_back(section, *pending);
        else it->second = *pending;
    }
    // Insert from the back so earlier offsets stay valid.
    std::vector<std::pair<std::size_t, std::string>> inserts;
    std::string appended;
    for (std::string_view s : sections_in_order()) {
        std::string block;
        for (const SettingDef& d : kSettings) {
            if (d.section != s || !d.persisted) continue;
            if (std::find(written.begin(), written.end(), &d) != written.end()) continue;
            block += ini_entry(d, setting_text(d, config), eol);
        }
        if (block.empty()) continue;
        auto it = std::find_if(section_end.begin(), section_end.end(),
                               [&](const auto& p) { return p.first == s; });
        if (it != section_end.end()) {
            inserts.emplace_back(it->second, std::move(block));
        } else {
            if (!out.empty() || !appended.empty()) appended += eol;
            appended += "[" + std::string(s) + "]" + std::string(eol) + block;
        }
    }
    // Then the values the table does not know, by section in first-seen order.
    std::vector<std::string> extra_sections;
    for (const IniValue& v : extra)
        if (std::find(extra_sections.begin(), extra_sections.end(), lower(v.section)) == extra_sections.end())
            extra_sections.push_back(lower(v.section));
    for (const std::string& s : extra_sections) {
        std::string block;
        for (std::size_t i = 0; i < extra.size(); ++i) {
            if (lower(extra[i].section) != s) continue;
            if (std::find(extra_written.begin(), extra_written.end(), i) != extra_written.end()) continue;
            if (!extra[i].comment.empty()) block += "; " + extra[i].comment + std::string(eol);
            block += extra[i].key + " = " + extra[i].value + std::string(eol);
        }
        if (block.empty()) continue;
        auto it = std::find_if(section_end.begin(), section_end.end(),
                               [&](const auto& p) { return p.first == s; });
        if (it != section_end.end()) {
            inserts.emplace_back(it->second, std::move(block));
        } else {
            if (!out.empty() || !appended.empty()) appended += eol;
            appended += "[" + s + "]" + std::string(eol) + block;
        }
    }
    std::sort(inserts.begin(), inserts.end(),
              [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [at, block] : inserts) out.insert(at, block);
    if (!appended.empty()) {
        if (!out.empty() && out.back() != '\n') out += eol;
        out += appended;
    }
    return out;
}

std::string default_config_text() {
    std::string out =
        "; OW2 DualSense configuration. Invalid or out-of-range values are\n"
        "; ignored and the default is used instead. Most settings apply at once\n"
        "; while the game runs (ow2ds_tool config menu changes them live);\n"
        "; docs/install.md lists which need a restart.\n";
    for (std::string_view s : sections_in_order()) {
        out += "\n[" + std::string(s) + "]\n";
        for (const SettingDef& d : kSettings)
            if (d.section == s && d.persisted) out += ini_entry(d, d.default_text, "\n");
    }
    return out;
}

std::string settings_markdown() {
    std::string out =
        "| Section | Key | Default | Applies | Meaning |\n|---|---|---|---|---|\n";
    for (const SettingDef& d : kSettings) {
        out += "| `[" + std::string(d.section) + "]` | `" + std::string(d.key) + "` | `" +
               std::string(d.default_text) + "` | " +
               (d.persisted ? (d.apply == SettingApply::Live ? "live" : "restart")
                            : "live, not saved") +
               " | " + std::string(d.description) + " Range: " + setting_range_text(d) + ". |\n";
    }
    return out;
}

}  // namespace ow2ds
