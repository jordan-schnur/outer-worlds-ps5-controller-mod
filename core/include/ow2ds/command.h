#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <variant>

#include "ow2ds/output_state.h"
#include "ow2ds/trigger_args.h"
#include "ow2ds/trigger_program.h"

namespace ow2ds {

enum class TriggerSide : std::uint8_t { Left, Right, Both };

struct HelloCommand {
    int version;
    bool operator==(const HelloCommand&) const = default;
};

struct TriggerCommand {
    TriggerSide side;
    TriggerArgs args;
    bool operator==(const TriggerCommand&) const = default;
};

// `triggerfeel <side> <mode> <interval_ms> [<burst_count> [<charge_ms>]]`:
// how the equipped weapon fires, for the trigger program; `triggerfeel <side>
// off` (an empty spec) stops it.
struct TriggerFeelCommand {
    TriggerSide side;
    std::optional<FeelSpec> spec;
    bool operator==(const TriggerFeelCommand&) const = default;
};

struct LightbarSolid {
    Rgb color;
    bool operator==(const LightbarSolid&) const = default;
};

struct LightbarCycle {
    Rgb first;
    Rgb second;
    float seconds;
    bool operator==(const LightbarCycle&) const = default;
};

struct LightbarRainbow {
    float seconds;
    bool operator==(const LightbarRainbow&) const = default;
};

struct LightbarReset {
    bool operator==(const LightbarReset&) const = default;
};

// `lightbar resting <r> <g> <b>`: the game's own resting colour, shown on
// `lightbar reset` unless [lightbar] resting = custom.
struct LightbarResting {
    Rgb color;
    bool operator==(const LightbarResting&) const = default;
};

using LightbarMode = std::variant<LightbarSolid, LightbarCycle, LightbarRainbow>;

struct PlayerLedsCommand {
    std::uint8_t mask;
    bool operator==(const PlayerLedsCommand&) const = default;
};

struct MicLedCommand {
    MicLed led;
    bool operator==(const MicLedCommand&) const = default;
};

// `haptics pause` / `haptics resume`: silences the audio-derived haptics
// (menus, conversations, loading) and leaves the game's rumble alone.
struct HapticsPauseCommand {
    bool paused;
    bool operator==(const HapticsPauseCommand&) const = default;
};

// `haptics gain <0-400>`: the audio path's strength in percent, for live
// tuning; replaces [haptics] gain until the DLL restarts.
struct HapticsGainCommand {
    std::uint16_t percent;
    bool operator==(const HapticsGainCommand&) const = default;
};

struct ResetCommand {
    bool operator==(const ResetCommand&) const = default;
};

using Command = std::variant<HelloCommand, TriggerCommand, TriggerFeelCommand, LightbarSolid,
                             LightbarCycle, LightbarRainbow, LightbarReset, LightbarResting,
                             PlayerLedsCommand, MicLedCommand,
                             HapticsPauseCommand, HapticsGainCommand, ResetCommand>;

// Parses one pipe line without its '\n'; a single trailing '\r' is tolerated.
// Returns nullopt for anything that is not exactly a line of the protocol in
// docs/architecture.md, including out-of-range arguments. Never throws.
std::optional<Command> parse_command(std::string_view line);

}  // namespace ow2ds
