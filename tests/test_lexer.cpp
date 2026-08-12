#include <catch2/catch_test_macros.hpp>

#include "mljsonrepair/lexer.hpp"

using namespace mljsonrepair;

TEST_CASE("parse_strict parses primitive values", "[lexer]") {
    REQUIRE(parse_strict("null").is_null());
    REQUIRE(parse_strict("true").as_boolean() == true);
    REQUIRE(parse_strict("false").as_boolean() == false);
    REQUIRE(parse_strict("42").as_number() == 42.0);
    REQUIRE(parse_strict("-3.5e2").as_number() == -350.0);
    REQUIRE(parse_strict("\"hi\"").as_string() == "hi");
}

TEST_CASE("parse_strict decodes string escapes", "[lexer]") {
    JsonValue value = parse_strict(R"("line1\nline2\tA")");
    REQUIRE(value.as_string() == "line1\nline2\tA");
}

TEST_CASE("parse_strict decodes surrogate pair escapes", "[lexer]") {
    // U+1F600 GRINNING FACE, encoded as a UTF-16 surrogate pair.
    JsonValue value = parse_strict(R"("😀")");
    REQUIRE(value.as_string() == "\xF0\x9F\x98\x80");
}

TEST_CASE("parse_strict parses nested objects and arrays", "[lexer]") {
    JsonValue value = parse_strict(R"({"a": [1, 2, {"b": true}], "c": null})");
    REQUIRE(value.is_object());

    const JsonValue* a = value.find("a");
    REQUIRE(a != nullptr);
    REQUIRE(a->is_array());
    REQUIRE(a->as_array().size() == 3);
    REQUIRE(a->as_array()[0].as_number() == 1.0);

    const JsonValue* b = a->as_array()[2].find("b");
    REQUIRE(b != nullptr);
    REQUIRE(b->as_boolean() == true);

    REQUIRE(value.find("c")->is_null());
    REQUIRE(value.find("missing") == nullptr);
}

TEST_CASE("parse_strict rejects malformed input", "[lexer]") {
    REQUIRE_THROWS_AS(parse_strict("{"), ParseError);
    REQUIRE_THROWS_AS(parse_strict("[1, 2,]"), ParseError);
    REQUIRE_THROWS_AS(parse_strict("\"unterminated"), ParseError);
    REQUIRE_THROWS_AS(parse_strict("{'a': 1}"), ParseError);
    REQUIRE_THROWS_AS(parse_strict(""), ParseError);
    REQUIRE_THROWS_AS(parse_strict("{\"a\": 1} trailing"), ParseError);
}

TEST_CASE("parse_strict round-trips through dump()", "[lexer]") {
    JsonValue value = parse_strict(R"({"x":1,"y":[true,false,null]})");
    REQUIRE(value.dump() == R"({"x":1,"y":[true,false,null]})");
}
