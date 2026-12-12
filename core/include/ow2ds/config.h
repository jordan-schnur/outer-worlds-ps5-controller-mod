#pragma once

#include "ow2ds/actuation.h"
#include "ow2ds/haptics_tuning.h"
#include "ow2ds/output_state.h"
#include "ow2ds/wwise_probe.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ow2ds {

enum class HapticsMode : std::uint8_t { Audio, Classic, Off };
enum class HapticsSource : std::uint8_t { Process, Endpoint, None };

struct Config {
    bool enabled = true;                  // [general] enabled
    bool log = true;                      // [general] log
    int slot = -1;                        // [input] slot: "auto" (-1) or 0-3
    bool touchpad_as_back = true;         // [input] touchpad_as_back
    bool rumble_enabled = true;           // [rumble] enabled
    float rumble_scale = 1.0f;            // [rumble] scale, 0.0-2.0
    float rumble_timeout_seconds = 0.0f;  // [rumble] timeout_seconds, 0 (never) to 60
    Rgb lightbar_color{0, 0, 255};        // [lightbar] color = r,g,b
    std::uint8_t player_leds = 0;         // [lightbar] player_leds, 0-31
    bool triggers_enabled = true;         // [triggers] enabled
    float trigger_strength_scale = 1.0f;  // [triggers] strength_scale, 0.0-1.0
    ActuationConfig actuation;            // [triggers] fire_at_break and its tuning
    HapticsMode haptics_mode = HapticsMode::Audio;        // [haptics] mode
    // Strength of the audio path. Research 6.2 [8] starts at 0.7; 0.5 is
    // ours, after the owner found the audio path too prominent.
    float haptics_gain = 0.5f;                            // [haptics] gain, 0.0-4.0
    // Research 6.2 [4]: 150 Hz keeps weapon and impact energy in the
    // 40-100 Hz band that is felt, not heard.
    float haptics_lowpass_hz = 150.0f;                    // [haptics] lowpass_hz, 40-1000
    float haptics_rumble_mix = 1.0f;                      // [haptics] rumble_mix, 0.0-2.0
    HapticsSource haptics_source = HapticsSource::Process;  // [haptics] source
    float haptics_rumble_low_hz = 70.0f;                  // [haptics] rumble_low_hz, 20-500
    float haptics_rumble_high_hz = 180.0f;                // [haptics] rumble_high_hz, 20-500
    HapticsTuning haptics;                                // [haptics] the gate and the rest
    // On while we find out which of the game's buses exist; it only logs.
    bool haptics_wwise_probe = true;                      // [haptics] wwise_probe
    std::vector<std::string> haptics_wwise_probe_buses = default_probe_buses();  // [haptics] wwise_probe_buses

    bool operator==(const Config&) const = default;
};

// Never throws and never fails: a missing, malformed or out-of-range value
// leaves that key at its default, since this runs inside the game process.
Config parse_config(std::string_view text);

std::string default_config_text();

}  // namespace ow2ds
