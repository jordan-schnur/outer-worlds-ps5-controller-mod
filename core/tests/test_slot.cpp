#include "doctest.h"

#include "ow2ds/slot.h"

using namespace ow2ds;
using Kind = SlotTarget::Kind;

namespace {
SlotTarget ds() { return {Kind::DualSense, 0}; }
SlotTarget sys(std::uint32_t n) { return {Kind::System, n}; }
SlotTarget none() { return {Kind::None, 0}; }
}  // namespace

TEST_CASE("slot: auto takes slot 0, a configured slot is kept") {
    CHECK(dualsense_slot(-1) == 0);
    CHECK(dualsense_slot(0) == 0);
    CHECK(dualsense_slot(2) == 2);
    CHECK(dualsense_slot(3) == 3);
    CHECK(dualsense_slot(4) == 0);
    CHECK(dualsense_slot(-7) == 0);
}

TEST_CASE("slot: not connected maps every index straight to the system") {
    for (std::uint32_t i = 0; i < kXInputUserCount; ++i) {
        CHECK(map_user_index(i, -1, false) == sys(i));
        CHECK(map_user_index(i, 2, false) == sys(i));
    }
}

TEST_CASE("slot: connected on auto shifts system pads up by one") {
    CHECK(map_user_index(0, -1, true) == ds());
    CHECK(map_user_index(1, -1, true) == sys(0));
    CHECK(map_user_index(2, -1, true) == sys(1));
    CHECK(map_user_index(3, -1, true) == sys(2));
}

TEST_CASE("slot: connected on a configured slot fills around it") {
    CHECK(map_user_index(0, 2, true) == sys(0));
    CHECK(map_user_index(1, 2, true) == sys(1));
    CHECK(map_user_index(2, 2, true) == ds());
    CHECK(map_user_index(3, 2, true) == sys(2));

    CHECK(map_user_index(0, 3, true) == sys(0));
    CHECK(map_user_index(3, 3, true) == ds());
}

TEST_CASE("slot: indices past the last user map to nothing") {
    CHECK(map_user_index(4, -1, true) == none());
    CHECK(map_user_index(4, -1, false) == none());
    CHECK(map_user_index(0xFF, -1, false) == none());
}

TEST_CASE("slot: system index back to game index") {
    CHECK(game_index_for_system(0, -1, false) == 0u);
    CHECK(game_index_for_system(3, -1, false) == 3u);
    CHECK(game_index_for_system(4, -1, false) == std::nullopt);

    CHECK(game_index_for_system(0, -1, true) == 1u);
    CHECK(game_index_for_system(2, -1, true) == 3u);
    CHECK(game_index_for_system(3, -1, true) == std::nullopt);  // hidden

    CHECK(game_index_for_system(0, 2, true) == 0u);
    CHECK(game_index_for_system(1, 2, true) == 1u);
    CHECK(game_index_for_system(2, 2, true) == 3u);
    CHECK(game_index_for_system(3, 2, true) == std::nullopt);
}

TEST_CASE("slot: forward and inverse agree") {
    for (int slot = -1; slot < 4; ++slot) {
        for (std::uint32_t i = 0; i < kXInputUserCount; ++i) {
            const SlotTarget t = map_user_index(i, slot, true);
            if (t.kind == Kind::System) CHECK(game_index_for_system(t.system_index, slot, true) == i);
        }
    }
}
