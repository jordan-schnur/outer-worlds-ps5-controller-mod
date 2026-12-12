#pragma once

#include <array>
#include <cstdint>

namespace ow2ds {

// The 11-byte adaptive trigger block exactly as it goes into the output
// report. Byte 0 is the effect mode; 0x05 releases the trigger.
struct TriggerEffect {
    std::array<std::uint8_t, 11> bytes{0x05};

    bool operator==(const TriggerEffect&) const = default;
};

struct Rgb {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;

    bool operator==(const Rgb&) const = default;
};

enum class MicLed : std::uint8_t { Off, On, Pulse };

// Everything the mod can make one controller do. The device layer turns the
// latest OutputState into an output report whenever it changes.
struct OutputState {
    std::uint8_t rumble_low = 0;   // left, heavy motor
    std::uint8_t rumble_high = 0;  // right, light motor
    Rgb lightbar{0, 0, 255};
    std::uint8_t player_leds = 0;  // 5-bit mask, bit 0 is the leftmost LED
    MicLed mic_led = MicLed::Off;
    TriggerEffect right_trigger;
    TriggerEffect left_trigger;
    // True while the actuators play an audio haptics stream: the report then
    // stops asserting emulated rumble, which would override the stream.
    bool audio_haptics = false;

    bool operator==(const OutputState&) const = default;
};

}  // namespace ow2ds
