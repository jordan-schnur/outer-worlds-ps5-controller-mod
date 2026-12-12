#include "doctest.h"

#include "ow2ds/command.h"
#include "ow2ds/trigger_line_log.h"

using namespace ow2ds;

namespace {
Command line(std::string_view text) {
    const auto c = parse_command(text);
    REQUIRE(c.has_value());
    return *c;
}
}  // namespace

TEST_CASE("trigger line log: a trigger line is logged when it changes that side") {
    TriggerLineLog log;
    CHECK(log.note(line("trigger right weapon 4 6 6")) == "pipe: right trigger weapon 4 6 6");
    CHECK_FALSE(log.note(line("trigger right weapon 4 6 6")).has_value());
    CHECK(log.note(line("trigger right off")) == "pipe: right trigger off");
    CHECK(log.note(line("trigger left feedback 3 2")) == "pipe: left trigger feedback 3 2");
    CHECK_FALSE(log.note(line("trigger left feedback 3 2")).has_value());
}

TEST_CASE("trigger line log: both sides count as each side") {
    TriggerLineLog log;
    CHECK(log.note(line("trigger both off")) == "pipe: both trigger off");
    CHECK_FALSE(log.note(line("trigger right off")).has_value());
    CHECK(log.note(line("trigger right weapon 4 6 6")).has_value());
    CHECK(log.note(line("trigger both off")).has_value());
    CHECK_FALSE(log.note(line("trigger both off")).has_value());
    // Each side keeps its own last line: a left change makes `both` news again.
    CHECK(log.note(line("trigger left weapon 3 5 4")).has_value());
    CHECK(log.note(line("trigger both off")).has_value());
    CHECK_FALSE(log.note(line("trigger left off")).has_value());
}

TEST_CASE("trigger line log: feel, haptics pause and reset") {
    TriggerLineLog log;
    CHECK(log.note(line("triggerfeel right automatic 100")) == "pipe: right trigger feel: automatic 100 0 0");
    CHECK_FALSE(log.note(line("triggerfeel right automatic 100")).has_value());
    CHECK(log.note(line("triggerfeel right off")) == "pipe: right trigger feel: off");
    CHECK(log.note(line("haptics pause")) == "pipe: haptics pause");
    CHECK_FALSE(log.note(line("haptics pause")).has_value());
    CHECK(log.note(line("haptics resume")) == "pipe: haptics resume");
    CHECK(log.note(line("reset")) == "pipe: reset");
    // After a reset the same trigger line is news again.
    CHECK(log.note(line("trigger right off")).has_value());
}

TEST_CASE("trigger line log: other lines say nothing; a disconnect forgets") {
    TriggerLineLog log;
    CHECK_FALSE(log.note(line("hello 1")).has_value());
    CHECK_FALSE(log.note(line("lightbar reset")).has_value());
    CHECK_FALSE(log.note(line("haptics gain 100")).has_value());
    CHECK(log.note(line("trigger right off")).has_value());
    log.forget();
    CHECK(log.note(line("trigger right off")).has_value());
}
