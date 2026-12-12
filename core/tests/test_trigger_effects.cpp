#include "doctest.h"

#include "ow2ds/trigger_effects.h"

#include <array>
#include <cmath>
#include <cstdint>

using namespace ow2ds;

namespace {

// Vectors below were computed by hand from Nielk1's factory code, byte by byte.
using Bytes = std::array<std::uint8_t, 11>;

Bytes enc(const TriggerArgs& a) {
    auto e = encode_trigger(a);
    REQUIRE(e.has_value());
    return e->bytes;
}

const Bytes kOff{0x05, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

}  // namespace

TEST_CASE("trigger off releases the trigger") {
    CHECK(trigger_off().bytes == kOff);
    CHECK(enc(TriggerOff{}) == kOff);
}

TEST_CASE("trigger feedback vectors") {
    CHECK(enc(TriggerFeedback{0, 8}) == Bytes{0x21, 0xFF, 0x03, 0xFF, 0xFF, 0xFF, 0x3F, 0, 0, 0, 0});
    CHECK(enc(TriggerFeedback{9, 1}) == Bytes{0x21, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0, 0, 0, 0});
    CHECK(enc(TriggerFeedback{5, 3}) == Bytes{0x21, 0xE0, 0x03, 0x00, 0x00, 0x49, 0x12, 0, 0, 0, 0});
}

TEST_CASE("trigger feedback with zero strength is off") {
    CHECK(enc(TriggerFeedback{0, 0}) == kOff);
    CHECK(enc(TriggerFeedback{5, 0}) == kOff);
}

TEST_CASE("trigger weapon vectors") {
    CHECK(enc(TriggerWeapon{2, 3, 1}) == Bytes{0x25, 0x0C, 0x00, 0x00, 0, 0, 0, 0, 0, 0, 0});
    CHECK(enc(TriggerWeapon{7, 8, 8}) == Bytes{0x25, 0x80, 0x01, 0x07, 0, 0, 0, 0, 0, 0, 0});
    CHECK(enc(TriggerWeapon{4, 6, 5}) == Bytes{0x25, 0x50, 0x00, 0x04, 0, 0, 0, 0, 0, 0, 0});
}

TEST_CASE("trigger weapon with zero strength is off") {
    CHECK(enc(TriggerWeapon{4, 6, 0}) == kOff);
}

TEST_CASE("trigger vibration vectors") {
    CHECK(enc(TriggerVibration{0, 8, 40}) == Bytes{0x26, 0xFF, 0x03, 0xFF, 0xFF, 0xFF, 0x3F, 0, 0, 0x28, 0});
    CHECK(enc(TriggerVibration{9, 1, 255}) == Bytes{0x26, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0, 0, 0xFF, 0});
    CHECK(enc(TriggerVibration{5, 3, 10}) == Bytes{0x26, 0xE0, 0x03, 0x00, 0x00, 0x49, 0x12, 0, 0, 0x0A, 0});
}

TEST_CASE("trigger vibration with zero amplitude or frequency is off") {
    CHECK(enc(TriggerVibration{0, 0, 40}) == kOff);
    CHECK(enc(TriggerVibration{0, 8, 0}) == kOff);
}

TEST_CASE("trigger multi feedback vectors") {
    CHECK(enc(TriggerMultiFeedback{{1, 0, 0, 0, 0, 0, 0, 0, 0, 0}}) ==
          Bytes{0x21, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0, 0, 0, 0});
    CHECK(enc(TriggerMultiFeedback{{0, 0, 0, 0, 0, 0, 0, 0, 0, 8}}) ==
          Bytes{0x21, 0x00, 0x02, 0x00, 0x00, 0x00, 0x38, 0, 0, 0, 0});
    CHECK(enc(TriggerMultiFeedback{{1, 2, 3, 4, 5, 6, 7, 8, 0, 0}}) ==
          Bytes{0x21, 0xFF, 0x00, 0x88, 0xC6, 0xFA, 0x00, 0, 0, 0, 0});
}

TEST_CASE("trigger multi feedback all zero is off") {
    CHECK(enc(TriggerMultiFeedback{}) == kOff);
}

TEST_CASE("trigger slope vectors") {
    // slope 7/9: strengths 1,2,3,3,4,5,6,6,7,8
    CHECK(enc(TriggerSlope{0, 9, 1, 8}) == Bytes{0x21, 0xFF, 0x03, 0x88, 0x34, 0xB6, 0x3E, 0, 0, 0, 0});
    // falling, zones before start silent, end strength held: 0,0,8,5,2,2,2,2,2,2
    CHECK(enc(TriggerSlope{2, 4, 8, 2}) == Bytes{0x21, 0xFC, 0x03, 0xC0, 0x99, 0x24, 0x09, 0, 0, 0, 0});
}

TEST_CASE("trigger slope rounds halves to even like the reference") {
    // zone 1 is 2.5 and the reference's Math.Round gives 2, not 3: 2,2,3,3,3,3,3,3,3,3
    CHECK(enc(TriggerSlope{0, 2, 2, 3}) == Bytes{0x21, 0xFF, 0x03, 0x89, 0x24, 0x49, 0x12, 0, 0, 0, 0});
}

TEST_CASE("trigger multi vibration vectors") {
    CHECK(enc(TriggerMultiVibration{30, {8, 0, 0, 0, 0, 0, 0, 0, 0, 0}}) ==
          Bytes{0x26, 0x01, 0x00, 0x07, 0x00, 0x00, 0x00, 0, 0, 0x1E, 0});
    CHECK(enc(TriggerMultiVibration{255, {1, 2, 3, 4, 5, 6, 7, 8, 0, 0}}) ==
          Bytes{0x26, 0xFF, 0x00, 0x88, 0xC6, 0xFA, 0x00, 0, 0, 0xFF, 0});
}

TEST_CASE("trigger multi vibration with zero frequency or all-zero amplitudes is off") {
    CHECK(enc(TriggerMultiVibration{0, {1, 1, 1, 1, 1, 1, 1, 1, 1, 1}}) == kOff);
    CHECK(enc(TriggerMultiVibration{40, {}}) == kOff);
}

TEST_CASE("trigger encode rejects out-of-range arguments") {
    CHECK_FALSE(encode_trigger(TriggerFeedback{10, 1}));
    CHECK_FALSE(encode_trigger(TriggerFeedback{0, 9}));
    CHECK_FALSE(encode_trigger(TriggerWeapon{1, 3, 1}));
    CHECK_FALSE(encode_trigger(TriggerWeapon{8, 9, 1}));
    CHECK_FALSE(encode_trigger(TriggerWeapon{4, 4, 1}));
    CHECK_FALSE(encode_trigger(TriggerWeapon{4, 3, 1}));
    CHECK_FALSE(encode_trigger(TriggerWeapon{4, 9, 1}));
    CHECK_FALSE(encode_trigger(TriggerWeapon{4, 6, 9}));
    CHECK_FALSE(encode_trigger(TriggerVibration{10, 1, 10}));
    CHECK_FALSE(encode_trigger(TriggerVibration{0, 9, 10}));
    CHECK_FALSE(encode_trigger(TriggerSlope{9, 9, 1, 1}));
    CHECK_FALSE(encode_trigger(TriggerSlope{3, 3, 1, 1}));
    CHECK_FALSE(encode_trigger(TriggerSlope{4, 3, 1, 1}));
    CHECK_FALSE(encode_trigger(TriggerSlope{0, 10, 1, 1}));
    CHECK_FALSE(encode_trigger(TriggerSlope{0, 5, 0, 1}));
    CHECK_FALSE(encode_trigger(TriggerSlope{0, 5, 1, 0}));
    CHECK_FALSE(encode_trigger(TriggerSlope{0, 5, 9, 1}));
    CHECK_FALSE(encode_trigger(TriggerSlope{0, 5, 1, 9}));
    CHECK_FALSE(encode_trigger(TriggerMultiFeedback{{0, 0, 0, 0, 0, 0, 0, 0, 0, 9}}));
    CHECK_FALSE(encode_trigger(TriggerMultiVibration{10, {0, 0, 0, 0, 0, 0, 0, 0, 0, 9}}));
}

TEST_CASE("trigger scale at 1.0 is the identity") {
    const TriggerArgs all[] = {TriggerOff{},
                               TriggerFeedback{3, 5},
                               TriggerWeapon{2, 6, 7},
                               TriggerVibration{4, 6, 30},
                               TriggerSlope{1, 7, 2, 8},
                               TriggerMultiFeedback{{1, 2, 3, 4, 5, 6, 7, 8, 0, 1}},
                               TriggerMultiVibration{20, {8, 7, 6, 5, 4, 3, 2, 1, 0, 1}}};
    for (const auto& a : all) CHECK(scale_trigger(a, 1.0f) == a);
    for (const auto& a : all) CHECK(scale_trigger(a, 7.0f) == a);  // clamped to 1.0
}

TEST_CASE("trigger scale at 0.0 makes every effect encode to off") {
    const TriggerArgs all[] = {TriggerOff{},
                               TriggerFeedback{3, 5},
                               TriggerWeapon{2, 6, 7},
                               TriggerVibration{4, 6, 30},
                               TriggerSlope{1, 7, 2, 8},
                               TriggerMultiFeedback{{1, 2, 3, 4, 5, 6, 7, 8, 0, 1}},
                               TriggerMultiVibration{20, {8, 7, 6, 5, 4, 3, 2, 1, 0, 1}}};
    for (const auto& a : all) CHECK(enc(scale_trigger(a, 0.0f)) == kOff);
    for (const auto& a : all) CHECK(enc(scale_trigger(a, -1.0f)) == kOff);
}

TEST_CASE("trigger scale at 0.5 halves with rounding and a floor of 1") {
    CHECK(scale_trigger(TriggerFeedback{3, 8}, 0.5f) == TriggerArgs{TriggerFeedback{3, 4}});
    CHECK(scale_trigger(TriggerFeedback{3, 3}, 0.5f) == TriggerArgs{TriggerFeedback{3, 2}});  // 1.5 rounds up
    CHECK(scale_trigger(TriggerFeedback{3, 1}, 0.5f) == TriggerArgs{TriggerFeedback{3, 1}});  // 0.5 floors to 1
    CHECK(scale_trigger(TriggerFeedback{3, 0}, 0.5f) == TriggerArgs{TriggerFeedback{3, 0}});  // zero stays zero
    CHECK(scale_trigger(TriggerWeapon{2, 6, 5}, 0.5f) == TriggerArgs{TriggerWeapon{2, 6, 3}});
    CHECK(scale_trigger(TriggerVibration{4, 8, 40}, 0.5f) == TriggerArgs{TriggerVibration{4, 4, 40}});
    CHECK(scale_trigger(TriggerSlope{1, 7, 2, 8}, 0.5f) == TriggerArgs{TriggerSlope{1, 7, 1, 4}});
    CHECK(scale_trigger(TriggerMultiFeedback{{1, 2, 3, 4, 5, 6, 7, 8, 0, 0}}, 0.5f) ==
          TriggerArgs{TriggerMultiFeedback{{1, 1, 2, 2, 3, 3, 4, 4, 0, 0}}});
    CHECK(scale_trigger(TriggerMultiVibration{25, {1, 2, 3, 4, 5, 6, 7, 8, 0, 0}}, 0.5f) ==
          TriggerArgs{TriggerMultiVibration{25, {1, 1, 2, 2, 3, 3, 4, 4, 0, 0}}});
}

TEST_CASE("trigger scale keeps a small positive factor audible") {
    CHECK(scale_trigger(TriggerFeedback{0, 8}, 0.01f) == TriggerArgs{TriggerFeedback{0, 1}});
}

TEST_CASE("trigger scale floors every effect at 1 for a small positive factor") {
    CHECK(scale_trigger(TriggerWeapon{2, 6, 8}, 0.01f) == TriggerArgs{TriggerWeapon{2, 6, 1}});
    CHECK(scale_trigger(TriggerVibration{4, 8, 40}, 0.01f) == TriggerArgs{TriggerVibration{4, 1, 40}});
    CHECK(scale_trigger(TriggerSlope{1, 7, 2, 8}, 0.01f) == TriggerArgs{TriggerSlope{1, 7, 1, 1}});
    CHECK(scale_trigger(TriggerMultiFeedback{{8, 0, 4, 0, 0, 0, 0, 0, 0, 1}}, 0.01f) ==
          TriggerArgs{TriggerMultiFeedback{{1, 0, 1, 0, 0, 0, 0, 0, 0, 1}}});
    CHECK(scale_trigger(TriggerMultiVibration{33, {8, 0, 0, 0, 0, 0, 0, 0, 0, 2}}, 0.01f) ==
          TriggerArgs{TriggerMultiVibration{33, {1, 0, 0, 0, 0, 0, 0, 0, 0, 1}}});
}

TEST_CASE("trigger scale treats NaN as silence") {
    CHECK(enc(scale_trigger(TriggerFeedback{3, 5}, std::nanf(""))) == kOff);
}
