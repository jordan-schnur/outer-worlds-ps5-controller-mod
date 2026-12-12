#pragma once

#include <array>
#include <cstdint>
#include <variant>

namespace ow2ds {

// Arguments of the Sony trigger effects, in the units of the pipe protocol
// (docs/architecture.md). The command parser produces these and the trigger
// encoder consumes them, so neither depends on the other.

struct TriggerOff {
    bool operator==(const TriggerOff&) const = default;
};

struct TriggerFeedback {
    std::uint8_t position = 0;  // 0-9
    std::uint8_t strength = 0;  // 0-8
    bool operator==(const TriggerFeedback&) const = default;
};

struct TriggerWeapon {
    std::uint8_t start = 2;     // 2-7
    std::uint8_t end = 3;       // start+1 to 8
    std::uint8_t strength = 0;  // 0-8
    bool operator==(const TriggerWeapon&) const = default;
};

struct TriggerVibration {
    std::uint8_t position = 0;   // 0-9
    std::uint8_t amplitude = 0;  // 0-8
    std::uint8_t frequency = 0;  // Hz
    bool operator==(const TriggerVibration&) const = default;
};

struct TriggerSlope {
    std::uint8_t start_position = 0;  // 0-8
    std::uint8_t end_position = 1;    // start_position+1 to 9
    std::uint8_t start_strength = 1;  // 1-8
    std::uint8_t end_strength = 1;    // 1-8
    bool operator==(const TriggerSlope&) const = default;
};

struct TriggerMultiFeedback {
    std::array<std::uint8_t, 10> strengths{};  // each 0-8
    bool operator==(const TriggerMultiFeedback&) const = default;
};

struct TriggerMultiVibration {
    std::uint8_t frequency = 0;                 // Hz
    std::array<std::uint8_t, 10> amplitudes{};  // each 0-8
    bool operator==(const TriggerMultiVibration&) const = default;
};

using TriggerArgs = std::variant<TriggerOff, TriggerFeedback, TriggerWeapon, TriggerVibration,
                                 TriggerSlope, TriggerMultiFeedback, TriggerMultiVibration>;

}  // namespace ow2ds
