#include "doctest.h"

#include <cstdlib>

#include "ow2ds/lightbar.h"

using namespace ow2ds;

namespace {
bool near(Rgb a, Rgb b, int tol) {
    return std::abs(a.r - b.r) <= tol && std::abs(a.g - b.g) <= tol && std::abs(a.b - b.b) <= tol;
}
}  // namespace

TEST_CASE("lightbar: starts solid at the default colour") {
    LightbarAnimator a(Rgb{1, 2, 3});
    CHECK(a.color_at(0) == Rgb{1, 2, 3});
    CHECK(a.color_at(1000) == Rgb{1, 2, 3});
    CHECK_FALSE(a.animated());
}

TEST_CASE("lightbar: solid is constant") {
    LightbarAnimator a(Rgb{0, 0, 255});
    a.set(LightbarSolid{Rgb{9, 8, 7}}, 5.0);
    CHECK(a.color_at(5.0) == Rgb{9, 8, 7});
    CHECK(a.color_at(500.0) == Rgb{9, 8, 7});
    CHECK_FALSE(a.animated());
}

TEST_CASE("lightbar: cycle fades first, second, first") {
    LightbarAnimator a(Rgb{0, 0, 255});
    const Rgb first{255, 0, 0};
    const Rgb second{0, 100, 200};
    a.set(LightbarCycle{first, second, 4.0}, 10.0);
    CHECK(a.animated());
    CHECK(a.color_at(10.0) == first);
    CHECK(a.color_at(12.0) == second);
    CHECK(a.color_at(14.0) == first);
    CHECK(a.color_at(16.0) == second);  // repeats
    CHECK(a.color_at(18.0) == first);

    const Rgb q = a.color_at(11.0);
    CHECK(q.r < 255);
    CHECK(q.r > 0);
    CHECK(q.g > 0);
    CHECK(q.g < 100);
    CHECK(q.b > 0);
    CHECK(q.b < 200);
}

TEST_CASE("lightbar: cycle before set time behaves as t=0") {
    LightbarAnimator a(Rgb{0, 0, 255});
    a.set(LightbarCycle{Rgb{10, 20, 30}, Rgb{200, 200, 200}, 2.0}, 10.0);
    CHECK(a.color_at(3.0) == Rgb{10, 20, 30});
}

TEST_CASE("lightbar: rainbow sweeps hue from red") {
    LightbarAnimator a(Rgb{0, 0, 255});
    a.set(LightbarRainbow{3.0}, 2.0);
    CHECK(a.animated());
    CHECK(near(a.color_at(2.0), Rgb{255, 0, 0}, 1));
    CHECK(near(a.color_at(3.0), Rgb{0, 255, 0}, 1));
    CHECK(near(a.color_at(4.0), Rgb{0, 0, 255}, 1));
    CHECK(near(a.color_at(5.0), Rgb{255, 0, 0}, 1));
    CHECK(near(a.color_at(0.0), Rgb{255, 0, 0}, 1));
}

TEST_CASE("lightbar: reset returns to the default colour") {
    LightbarAnimator a(Rgb{4, 5, 6});
    a.set(LightbarRainbow{1.0}, 0.0);
    a.reset(1.0);
    CHECK(a.color_at(1.3) == Rgb{4, 5, 6});
    CHECK_FALSE(a.animated());
    a.set(LightbarCycle{Rgb{1, 1, 1}, Rgb{2, 2, 2}, 1.0}, 0.0);
    CHECK(a.animated());
    a.reset(2.0);
    CHECK_FALSE(a.animated());
}

TEST_CASE("lightbar: degenerate periods do not misbehave") {
    LightbarAnimator a(Rgb{0, 0, 255});
    a.set(LightbarCycle{Rgb{7, 7, 7}, Rgb{9, 9, 9}, 0.0}, 0.0);
    CHECK(a.color_at(1.0) == Rgb{7, 7, 7});
    a.set(LightbarRainbow{0.0}, 0.0);
    CHECK(near(a.color_at(1.0), Rgb{255, 0, 0}, 1));
}
