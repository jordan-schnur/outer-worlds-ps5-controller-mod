#include "doctest.h"

#include <string>
#include <vector>

#include "ow2ds/line_buffer.h"

using namespace ow2ds;
using Lines = std::vector<std::string>;

TEST_CASE("line: yields complete lines only") {
    LineBuffer b;
    CHECK(b.feed("trigger left off\nlightbar re") == Lines{"trigger left off"});
    CHECK(b.feed("set\n") == Lines{"lightbar reset"});
    CHECK(b.feed("") == Lines{});
}

TEST_CASE("line: several lines in one chunk") {
    LineBuffer b;
    CHECK(b.feed("a\nb\n\nc\n") == Lines{"a", "b", "", "c"});
}

TEST_CASE("line: strips a trailing carriage return") {
    LineBuffer b;
    CHECK(b.feed("reset\r\nhello 1\r") == Lines{"reset"});
    CHECK(b.feed("\n") == Lines{"hello 1"});
}

TEST_CASE("line: overlong line is dropped whole and the buffer recovers") {
    LineBuffer b(8);
    CHECK(b.feed("12345678\n") == Lines{"12345678"});  // exactly the limit is fine
    CHECK(b.take_dropped() == 0);

    CHECK(b.feed("123456789") == Lines{});
    CHECK(b.feed("more garbage") == Lines{});
    CHECK(b.feed("still\nok\n") == Lines{"ok"});
    CHECK(b.take_dropped() == 1);
    CHECK(b.take_dropped() == 0);
}

TEST_CASE("line: overlong line within one chunk") {
    LineBuffer b(4);
    CHECK(b.feed("abcdefgh\nab\n") == Lines{"ab"});
    CHECK(b.take_dropped() == 1);
}

TEST_CASE("line: carriage return does not count toward the limit") {
    LineBuffer b(4);
    CHECK(b.feed("abcd\r\n") == Lines{"abcd"});
    CHECK(b.take_dropped() == 0);
}

TEST_CASE("line: clear forgets a partial line and an overlong one") {
    LineBuffer b(4);
    b.feed("tri");
    b.clear();
    CHECK(b.feed("gx\n") == Lines{"gx"});

    b.feed("toolong");
    b.clear();
    CHECK(b.feed("ok\n") == Lines{"ok"});
}

TEST_CASE("line: binary bytes pass through untouched") {
    LineBuffer b;
    const std::string chunk("a\0b\n", 4);
    const Lines lines = b.feed(chunk);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0] == std::string("a\0b", 3));
}
