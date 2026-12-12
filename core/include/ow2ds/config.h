#pragma once

#include "ow2ds/actuation.h"
#include "ow2ds/bus_drive.h"
#include "ow2ds/haptics_tuning.h"
#include "ow2ds/output_state.h"
#include "ow2ds/shot_kick.h"
#include "ow2ds/ui_ticks.h"
#include "ow2ds/wwise_probe.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ow2ds {

enum class HapticsMode : std::uint8_t { Audio, Classic, Off };
enum class HapticsSource : std::uint8_t { Process, Endpoint, None };
// mix: the gated capture alone. buses: the same, opened and closed by the
// share of chosen Wwise buses in the game's mix (ow2ds/bus_drive.h).
enum class HapticsDrive : std::uint8_t { Mix, Buses };

struct Config {
    bool enabled = true;                  // [general] enabled
    bool log = true;                      // [general] log
    // Design guide O2: one switch for every trigger effect, the game's
    // rumble and the audio haptics, for players who must avoid them.
    bool effects = true;                  // [general] effects
    int slot = -1;                        // [input] slot: "auto" (-1) or 0-3
    bool touchpad_as_back = true;         // [input] touchpad_as_back
    bool rumble_enabled = true;           // [rumble] enabled
    float rumble_scale = 1.0f;            // [rumble] scale, 0.0-2.0
    float rumble_timeout_seconds = 0.0f;  // [rumble] timeout_seconds, 0 (never) to 60
    Rgb lightbar_color{0, 0, 255};        // [lightbar] color = r,g,b
    std::uint8_t player_leds = 0;         // [lightbar] player_leds, 0-31
    // Design guide L10: an off switch, a brightness scale, flashing off.
    bool lightbar_enabled = true;         // [lightbar] enabled
    float lightbar_brightness = 1.0f;     // [lightbar] brightness, 0.0-1.0
    bool lightbar_flashing = true;        // [lightbar] flashing
    // false (game): with no state showing, the game's own resting colour
    // when the Lua mod has sent one, else `color`; true (custom): `color`.
    bool lightbar_resting_custom = false; // [lightbar] resting
    bool triggers_enabled = true;         // [triggers] enabled
    float trigger_strength_scale = 1.0f;  // [triggers] strength_scale, 0.0-1.0
    // Design guide O5: resistance and vibration on separate scales, applied
    // on top of strength_scale (Doom Eternal's split).
    float trigger_resistance_scale = 1.0f;  // [triggers] resistance_scale, 0.0-1.0
    float trigger_vibration_scale = 1.0f;   // [triggers] vibration_scale, 0.0-1.0
    // Per-weapon trigger feel (docs/trigger-feel.md): whether the DLL plays
    // the triggerfeel lines it is sent, and the share of strength_scale
    // applied to what the trigger program adds.
    bool trigger_feel = true;               // [triggers] feel
    float trigger_feel_scale = 1.0f;        // [triggers] feel_scale, 0.1-1.0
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
    // How much captured sound may wait for the sender, in ms. 32 is the
    // sender's constants from before T40; see docs/architecture.md before
    // lowering it.
    float haptics_ring_ms = 32.0f;                        // [haptics] ring_ms, 16-64
    // On while we find out which of the game's buses exist; it only logs.
    bool haptics_wwise_probe = true;                      // [haptics] wwise_probe
    std::vector<std::string> haptics_wwise_probe_buses = default_probe_buses();  // [haptics] wwise_probe_buses
    // Mix until the IC has compared the two in play.
    HapticsDrive haptics_drive = HapticsDrive::Mix;       // [haptics] drive
    // Ours, from the probe on 2026-12-12: gunfire is on SFX, Impacts is its
    // own bus, and no music bus was found, so music stays out by construction.
    std::vector<std::string> haptics_drive_buses = {"SFX", "Impacts"};  // [haptics] drive_buses
    BusDriveTuning haptics_bus_drive;                     // [haptics] drive_share_floor and the rest
    UiTickTuning haptics_ui_ticks;                        // [haptics] ui_ticks and the rest
    ShotKickTuning haptics_shot_kick;                     // [haptics] shot_kick and the rest

    // The game's own toggles as the Lua mod last mirrored them (design guide
    // O6: either one off means off). Runtime only: never read from or saved
    // to ow2ds.ini, and on until the Lua mod says otherwise.
    bool game_rumble = true;              // [game] rumble
    bool game_triggers = true;            // [game] adaptive_triggers
    bool game_lightbar = true;            // [game] lightbar

    bool operator==(const Config&) const = default;
};

// Never throws and never fails: a missing, malformed or out-of-range value
// leaves that key at its default, since this runs inside the game process.
// The keys and their rules are the table in settings.h.
Config parse_config(std::string_view text);

// Generated from the settings table.
std::string default_config_text();

}  // namespace ow2ds
