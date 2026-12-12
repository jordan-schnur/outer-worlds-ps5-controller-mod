#include "doctest.h"

#include "ow2ds/rate_limit.h"

using namespace ow2ds;

TEST_CASE("rate limit: a burst per window, then counts what it swallowed") {
    RateLimit r(2, 10.0);
    std::uint64_t suppressed = 99;
    CHECK(r.allow(0.0, suppressed));
    CHECK(suppressed == 0);
    CHECK(r.allow(1.0, suppressed));
    CHECK_FALSE(r.allow(2.0, suppressed));
    CHECK_FALSE(r.allow(3.0, suppressed));
    CHECK_FALSE(r.allow(9.9, suppressed));

    CHECK(r.allow(10.0, suppressed));
    CHECK(suppressed == 3);
    CHECK(r.allow(10.5, suppressed));
    CHECK(suppressed == 0);
}
