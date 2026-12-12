#include "doctest.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "ow2ds/wav.h"

using namespace ow2ds;

namespace {

void put16(std::vector<std::uint8_t>& b, std::uint16_t v) {
    b.push_back(static_cast<std::uint8_t>(v));
    b.push_back(static_cast<std::uint8_t>(v >> 8));
}
void put32(std::vector<std::uint8_t>& b, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}
void tag(std::vector<std::uint8_t>& b, const char* t) { b.insert(b.end(), t, t + 4); }

std::vector<std::uint8_t> wav(std::uint16_t format, std::uint16_t channels, std::uint32_t rate,
                              std::uint16_t bits, const std::vector<std::uint8_t>& data,
                              bool extra_chunk = false) {
    std::vector<std::uint8_t> b;
    tag(b, "RIFF");
    put32(b, 0);  // patched below
    tag(b, "WAVE");
    if (extra_chunk) {
        tag(b, "LIST");
        put32(b, 3);
        b.insert(b.end(), {'a', 'b', 'c', 0});  // odd size, padded
    }
    tag(b, "fmt ");
    put32(b, 16);
    put16(b, format);
    put16(b, channels);
    put32(b, rate);
    put32(b, rate * channels * bits / 8);
    put16(b, static_cast<std::uint16_t>(channels * bits / 8));
    put16(b, bits);
    tag(b, "data");
    put32(b, static_cast<std::uint32_t>(data.size()));
    b.insert(b.end(), data.begin(), data.end());
    const std::uint32_t riff = static_cast<std::uint32_t>(b.size() - 8);
    std::memcpy(b.data() + 4, &riff, 4);
    return b;
}

}  // namespace

TEST_CASE("wav: 16-bit PCM stereo") {
    std::vector<std::uint8_t> data;
    put16(data, 0x4000);  // 0.5
    put16(data, 0xC000);  // -0.5
    put16(data, 0x7FFF);
    put16(data, 0x0000);
    const auto w = parse_wav(wav(1, 2, 48000, 16, data, true));
    REQUIRE(w);
    CHECK(w->sample_rate == 48000);
    CHECK(w->channels == 2);
    REQUIRE(w->samples.size() == 4);
    CHECK(w->samples[0] == doctest::Approx(0.5f));
    CHECK(w->samples[1] == doctest::Approx(-0.5f));
    CHECK(w->frames() == 2);
}

TEST_CASE("wav: 32-bit float mono") {
    std::vector<std::uint8_t> data(8);
    const float a = 0.25f, b = -1.0f;
    std::memcpy(data.data(), &a, 4);
    std::memcpy(data.data() + 4, &b, 4);
    const auto w = parse_wav(wav(3, 1, 96000, 32, data));
    REQUIRE(w);
    CHECK(w->channels == 1);
    CHECK(w->samples == std::vector<float>{0.25f, -1.0f});
}

TEST_CASE("wav: rejects what it cannot read") {
    CHECK_FALSE(parse_wav({}));
    std::vector<std::uint8_t> data(4, 0);
    CHECK_FALSE(parse_wav(wav(1, 2, 48000, 24, data)));  // 24-bit
    CHECK_FALSE(parse_wav(wav(2, 2, 48000, 16, data)));  // ADPCM
    CHECK_FALSE(parse_wav(wav(1, 0, 48000, 16, data)));
    auto truncated = wav(1, 2, 48000, 16, data);
    truncated.resize(truncated.size() - 2);  // data shorter than its header says
    const auto w = parse_wav(truncated);
    REQUIRE(w);  // reads what is there, whole frames only
    CHECK(w->frames() == 0);
    std::vector<std::uint8_t> junk(100, 0x41);
    CHECK_FALSE(parse_wav(junk));
}
