#include "doctest.h"

#include "ow2ds/controller_state.h"
#include "ow2ds/output_state.h"
#include "ow2ds/version.h"

#include <string>

TEST_CASE("defaults describe a controller at rest") {
    ow2ds::ControllerState state;
    CHECK(state.left_x == 0x80);
    CHECK(state.buttons == 0);

    ow2ds::OutputState out;
    CHECK(out.right_trigger.bytes[0] == 0x05);
    CHECK(out.left_trigger.bytes[1] == 0x00);
    CHECK(std::string(ow2ds::version()) == "0.1.0");
}
