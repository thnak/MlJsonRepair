#include <catch2/catch_test_macros.hpp>

#include "mljsonrepair/lexer.hpp"
#include "mljsonrepair/repairer.hpp"

using namespace mljsonrepair;

namespace {

JsonValue repair_value(std::string_view text, int max_iterations = 8) {
    Repairer repairer = Repairer::builder().max_iterations(max_iterations).build();
    return repairer.repair(text).value;
}

} // namespace

TEST_CASE("repair fixes an unterminated string", "[repair]") {
    JsonValue value = repair_value(R"({"name": "Ada)");
    REQUIRE(value.find("name")->as_string() == "Ada");
}

TEST_CASE("repair closes a missing closing brace", "[repair]") {
    JsonValue value = repair_value(R"({"a":1)");
    REQUIRE(value.find("a")->as_number() == 1.0);
}

TEST_CASE("repair closes a missing closing bracket", "[repair]") {
    JsonValue value = repair_value(R"([1,2,3)");
    REQUIRE(value.as_array().size() == 3);
}

TEST_CASE("repair closes multiple levels of missing nesting in one shot", "[repair]") {
    JsonValue value = repair_value(R"({"a":[1,2)");
    REQUIRE(value.find("a")->as_array().size() == 2);
}

TEST_CASE("repair removes a trailing comma in an object", "[repair]") {
    JsonValue value = repair_value(R"({"a":1,})");
    REQUIRE(value.as_object().size() == 1);
    REQUIRE(value.find("a")->as_number() == 1.0);
}

TEST_CASE("repair removes a trailing comma in an array", "[repair]") {
    JsonValue value = repair_value(R"([1,2,])");
    REQUIRE(value.as_array().size() == 2);
}

TEST_CASE("repair quotes bare object keys", "[repair]") {
    JsonValue value = repair_value(R"({name: "Ada", age: 30})");
    REQUIRE(value.find("name")->as_string() == "Ada");
    REQUIRE(value.find("age")->as_number() == 30.0);
}

TEST_CASE("repair converts single-quoted strings", "[repair]") {
    JsonValue value = repair_value(R"({'name': 'Ada'})");
    REQUIRE(value.find("name")->as_string() == "Ada");
}

TEST_CASE("repair converts single-quoted strings containing an escaped double quote", "[repair]") {
    JsonValue value = repair_value(R"({'quote': 'she said "hi"'})");
    REQUIRE(value.find("quote")->as_string() == "she said \"hi\"");
}

TEST_CASE("repair normalizes Python literals", "[repair]") {
    JsonValue value = repair_value(R"({"active": True, "deleted": False, "meta": None})");
    REQUIRE(value.find("active")->as_boolean() == true);
    REQUIRE(value.find("deleted")->as_boolean() == false);
    REQUIRE(value.find("meta")->is_null());
}

TEST_CASE("repair strips a markdown code fence wrapping the document", "[repair]") {
    JsonValue value = repair_value("```json\n{\"a\":1}\n```");
    REQUIRE(value.find("a")->as_number() == 1.0);
}

TEST_CASE("repair strips a line comment", "[repair]") {
    JsonValue value = repair_value("{\"a\":1 // trailing note\n}");
    REQUIRE(value.find("a")->as_number() == 1.0);
}

TEST_CASE("repair strips a block comment", "[repair]") {
    JsonValue value = repair_value("{/* leading note */ \"a\":1}");
    REQUIRE(value.find("a")->as_number() == 1.0);
}

TEST_CASE("repair discards trailing prose after a complete value", "[repair]") {
    JsonValue value = repair_value(R"({"a":1} that's the answer)");
    REQUIRE(value.find("a")->as_number() == 1.0);
}

TEST_CASE("repair combines multiple simultaneous defects across passes", "[repair]") {
    JsonValue value = repair_value(R"({'a': 1, 'b': 2,)", 8);
    REQUIRE(value.find("a")->as_number() == 1.0);
    REQUIRE(value.find("b")->as_number() == 2.0);
}

TEST_CASE("repair records a RepairNote per applied fix and sets was_malformed", "[repair]") {
    Repairer repairer = Repairer::builder().build();
    RepairResult result = repairer.repair(R"({"a":1,})");
    REQUIRE(result.was_malformed);
    REQUIRE_FALSE(result.repairs.empty());
}

TEST_CASE("well-formed input produces no repairs", "[repair]") {
    Repairer repairer = Repairer::builder().build();
    RepairResult result = repairer.repair(R"({"a":1})");
    REQUIRE_FALSE(result.was_malformed);
    REQUIRE(result.repairs.empty());
}

TEST_CASE("repair gives up on truly unrecoverable input", "[repair]") {
    Repairer repairer = Repairer::builder().max_iterations(4).build();
    REQUIRE_THROWS_AS(repairer.repair("}}}}"), ParseError);
}

TEST_CASE("repair with too few max_iterations for many defects fails predictably", "[repair]") {
    Repairer repairer = Repairer::builder().max_iterations(1).build();
    REQUIRE_THROWS_AS(repairer.repair(R"({a: 1, b: 2, c: 3})"), ParseError);
}
