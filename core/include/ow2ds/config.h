#pragma once

#include "ow2ds/output_state.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace ow2ds {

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

    bool operator==(const Config&) const = default;
};

// Never throws and never fails: a missing, malformed or out-of-range value
// leaves that key at its default, since this runs inside the game process.
Config parse_config(std::string_view text);

std::string default_config_text();

}  // namespace ow2ds
