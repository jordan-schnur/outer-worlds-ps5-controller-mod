#include "ow2ds/wav.h"

#include <algorithm>
#include <cstring>

namespace ow2ds {
namespace {

constexpr std::uint16_t kFormatPcm = 1;
constexpr std::uint16_t kFormatFloat = 3;
constexpr std::uint16_t kFormatExtensible = 0xFFFE;

std::uint16_t le16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | p[1] << 8);
}
std::uint32_t le32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8 |
           static_cast<std::uint32_t>(p[2]) << 16 | static_cast<std::uint32_t>(p[3]) << 24;
}
bool is(const std::uint8_t* p, const char* tag) { return std::memcmp(p, tag, 4) == 0; }

}  // namespace

std::optional<WavAudio> parse_wav(std::span<const std::uint8_t> b) {
    if (b.size() < 12 || !is(b.data(), "RIFF") || !is(b.data() + 8, "WAVE")) return std::nullopt;

    std::uint16_t format = 0, channels = 0, bits = 0;
    std::uint32_t rate = 0;
    bool have_format = false;
    std::size_t pos = 12;
    while (pos + 8 <= b.size()) {
        const std::uint8_t* chunk = b.data() + pos;
        const std::uint32_t size = le32(chunk + 4);
        const std::size_t body = pos + 8;
        const std::size_t available = b.size() - body;

        if (is(chunk, "fmt ")) {
            if (size < 16 || available < 16) return std::nullopt;
            format = le16(chunk + 8);
            channels = le16(chunk + 10);
            rate = le32(chunk + 12);
            bits = le16(chunk + 22);
            if (format == kFormatExtensible) {
                // The real format is the first two bytes of the sub-format GUID.
                if (size < 40 || available < 40) return std::nullopt;
                format = le16(chunk + 8 + 24);
            }
            have_format = true;
        } else if (is(chunk, "data")) {
            if (!have_format || channels == 0 || rate == 0) return std::nullopt;
            const bool pcm16 = format == kFormatPcm && bits == 16;
            const bool float32 = format == kFormatFloat && bits == 32;
            if (!pcm16 && !float32) return std::nullopt;
            const std::size_t bytes = std::min<std::size_t>(size, available);
            const std::size_t sample_bytes = bits / 8;
            const std::size_t frames = bytes / (sample_bytes * channels);
            WavAudio w;
            w.sample_rate = rate;
            w.channels = channels;
            w.samples.resize(frames * channels);
            const std::uint8_t* p = b.data() + body;
            for (std::size_t i = 0; i < w.samples.size(); ++i, p += sample_bytes) {
                if (pcm16) {
                    w.samples[i] = static_cast<float>(static_cast<std::int16_t>(le16(p))) / 32768.0f;
                } else {
                    float v = 0.0f;
                    std::memcpy(&v, p, sizeof(v));
                    w.samples[i] = v;
                }
            }
            return w;
        }
        // Chunks are padded to an even size.
        pos = body + size + (size & 1u);
    }
    return std::nullopt;
}

}  // namespace ow2ds
