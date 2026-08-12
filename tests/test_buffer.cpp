#include <stdexcept>

#include <catch2/catch_test_macros.hpp>

#include "mljsonrepair/buffer.hpp"

using mljsonrepair::StreamBuffer;

TEST_CASE("StreamBuffer accumulates appended chunks", "[buffer]") {
    StreamBuffer buffer;
    buffer.append("hello, ");
    buffer.append("world");
    REQUIRE(buffer.view() == "hello, world");
    REQUIRE(buffer.size() == 12);
}

TEST_CASE("StreamBuffer commit advances the view without discarding storage", "[buffer]") {
    StreamBuffer buffer;
    buffer.append("abcdef");
    buffer.commit(3);
    REQUIRE(buffer.view() == "def");
    REQUIRE(buffer.size() == 3);

    buffer.append("gh");
    REQUIRE(buffer.view() == "defgh");
}

TEST_CASE("StreamBuffer compact reclaims committed bytes", "[buffer]") {
    StreamBuffer buffer;
    buffer.append("abcdef");
    buffer.commit(4);
    buffer.compact();
    REQUIRE(buffer.view() == "ef");
    REQUIRE(buffer.size() == 2);
}

TEST_CASE("StreamBuffer commit past the available bytes throws", "[buffer]") {
    StreamBuffer buffer;
    buffer.append("ab");
    REQUIRE_THROWS_AS(buffer.commit(3), std::out_of_range);
}

TEST_CASE("StreamBuffer clear resets to empty", "[buffer]") {
    StreamBuffer buffer;
    buffer.append("abc");
    buffer.clear();
    REQUIRE(buffer.empty());
    REQUIRE(buffer.size() == 0);
}
