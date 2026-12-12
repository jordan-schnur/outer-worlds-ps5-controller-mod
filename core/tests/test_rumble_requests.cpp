#include "doctest.h"

#include "ow2ds/rumble_requests.h"

using namespace ow2ds;

namespace {
bool same(const std::optional<RumbleRequest>& r, std::uint8_t low, std::uint8_t high, double time) {
    return r && r->rumble.low == low && r->rumble.high == high && r->time == time;
}
}  // namespace

TEST_CASE("rumble requests: each request is taken once") {
    RumbleRequests r;
    CHECK_FALSE(r.take());
    r.request(Rumble{10, 20}, 1.0);
    CHECK(same(r.take(), 10, 20, 1.0));
    CHECK_FALSE(r.take());
    r.request(Rumble{1, 2}, 2.0);
    r.request(Rumble{3, 4}, 3.0);
    CHECK(same(r.take(), 3, 4, 3.0));  // the latest wins
}

TEST_CASE("rumble requests: disabling stops the motors") {
    RumbleRequests r;
    r.request(Rumble{10, 20}, 1.0);
    r.take();
    r.set_enabled(false, 2.0);
    CHECK_FALSE(r.enabled());
    CHECK(same(r.take(), 0, 0, 2.0));
}

TEST_CASE("rumble requests: a request while disabled is kept and applied on re-enable") {
    RumbleRequests r;
    r.set_enabled(false, 1.0);
    r.take();
    r.request(Rumble{50, 60}, 2.0);
    CHECK_FALSE(r.take());  // motors stay off
    r.set_enabled(true, 5.0);
    CHECK(r.enabled());
    CHECK(same(r.take(), 50, 60, 5.0));
}

TEST_CASE("rumble requests: re-enable restores the rumble from before the disable") {
    RumbleRequests r;
    r.request(Rumble{7, 8}, 1.0);
    r.set_enabled(false, 2.0);
    r.set_enabled(true, 3.0);
    CHECK(same(r.take(), 7, 8, 3.0));
}

TEST_CASE("rumble requests: enabling when already enabled changes nothing") {
    RumbleRequests r;
    r.request(Rumble{7, 8}, 1.0);
    r.take();
    r.set_enabled(true, 2.0);
    CHECK_FALSE(r.take());
}

TEST_CASE("rumble requests: rescaling keeps the request's time") {
    RumbleRequests r;
    r.request(Rumble{100, 200}, 1.0);
    r.take();
    // A live settings change re-maps the motors the game already asked for;
    // the time stays, so a rumble timeout still counts from the game's call.
    r.rescale(Rumble{50, 100});
    CHECK(same(r.take(), 50, 100, 1.0));
    r.set_enabled(false, 2.0);
    r.take();
    r.rescale(Rumble{10, 10});
    CHECK_FALSE(r.take());  // disabled: nothing reaches the motors
    r.set_enabled(true, 3.0);
    CHECK(same(r.take(), 10, 10, 3.0));
}
