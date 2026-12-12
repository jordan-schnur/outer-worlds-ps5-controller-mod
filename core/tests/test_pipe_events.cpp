#include "doctest.h"

#include "ow2ds/pipe_events.h"

using namespace ow2ds;

namespace {
const Command kReset = ResetCommand{};
const Command kLeds = PlayerLedsCommand{3};
}  // namespace

TEST_CASE("pipe events: commands and disconnects come out in order") {
    PipeEventQueue q(8);
    CHECK(q.push_command(kLeds));
    q.push_client_gone();
    CHECK(q.push_command(kReset));
    const auto events = q.take();
    REQUIRE(events.size() == 3);
    CHECK(events[0] == PipeEvent{kLeds});
    CHECK(events[1] == PipeEvent{});
    CHECK(events[2] == PipeEvent{kReset});
    CHECK(q.take().empty());
}

TEST_CASE("pipe events: back-to-back disconnects collapse into one") {
    PipeEventQueue q(8);
    for (int i = 0; i < 100; ++i) q.push_client_gone();
    const auto events = q.take();
    REQUIRE(events.size() == 1);
    CHECK_FALSE(events[0].has_value());
}

TEST_CASE("pipe events: commands past the cap are dropped") {
    PipeEventQueue q(3);
    CHECK(q.push_command(kLeds));
    CHECK(q.push_command(kLeds));
    CHECK(q.push_command(kLeds));
    CHECK_FALSE(q.push_command(kReset));
    CHECK(q.take().size() == 3);
}

TEST_CASE("pipe events: a disconnect on a full queue replaces the newest command") {
    PipeEventQueue q(2);
    q.push_command(kLeds);
    q.push_command(kReset);
    q.push_client_gone();
    const auto events = q.take();
    REQUIRE(events.size() == 2);
    CHECK(events[0] == PipeEvent{kLeds});
    CHECK_FALSE(events[1].has_value());
}
