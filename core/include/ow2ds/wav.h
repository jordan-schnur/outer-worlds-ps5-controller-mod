#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace ow2ds {

// A decoded WAV file, for `ow2ds_tool haptics-file`.
struct WavAudio {
    std::uint32_t sample_rate = 0;
    std::uint16_t channels = 0;
    std::vector<float> samples;  // interleaved, full scale +-1

    std::size_t frames() const { return channels == 0 ? 0 : samples.size() / channels; }
};

// 16-bit PCM or 32-bit float, plain or WAVE_FORMAT_EXTENSIBLE; anything else
// is nullopt. A data chunk cut short is read up to its last whole frame.
std::optional<WavAudio> parse_wav(std::span<const std::uint8_t> bytes);

}  // namespace ow2ds
