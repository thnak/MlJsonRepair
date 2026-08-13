#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "mljsonrepair/lexer.hpp"
#include "mljsonrepair/repairer.hpp"
#include "mljsonrepair/schema.hpp"

using namespace mljsonrepair;

TEST_CASE("CompiledSchema parses a type constraint", "[schema]") {
    CompiledSchema schema = CompiledSchema::parse(R"({"type":"string"})");
    REQUIRE(schema.accepts_type(JsonType::String));
    REQUIRE_FALSE(schema.accepts_type(JsonType::Number));
}

TEST_CASE("CompiledSchema parses a type array", "[schema]") {
    CompiledSchema schema = CompiledSchema::parse(R"({"type":["string","null"]})");
    REQUIRE(schema.accepts_type(JsonType::String));
    REQUIRE(schema.accepts_type(JsonType::Null));
    REQUIRE_FALSE(schema.accepts_type(JsonType::Boolean));
}

TEST_CASE("CompiledSchema with no type constraint accepts everything", "[schema]") {
    CompiledSchema schema = CompiledSchema::parse(R"({})");
    REQUIRE(schema.accepts_type(JsonType::String));
    REQUIRE(schema.accepts_type(JsonType::Object));
    REQUIRE(schema.accepts_type(JsonType::Null));
}

TEST_CASE("CompiledSchema treats 'integer' as accepting JSON numbers", "[schema]") {
    CompiledSchema schema = CompiledSchema::parse(R"({"type":"integer"})");
    REQUIRE(schema.accepts_type(JsonType::Number));
}

TEST_CASE("CompiledSchema parses required", "[schema]") {
    CompiledSchema schema = CompiledSchema::parse(R"({"type":"object","required":["a","b"]})");
    REQUIRE(schema.required().size() == 2);
    REQUIRE(schema.required()[0] == "a");
    REQUIRE(schema.required()[1] == "b");
}

TEST_CASE("CompiledSchema parses nested properties", "[schema]") {
    CompiledSchema schema = CompiledSchema::parse(
        R"({"type":"object","properties":{"name":{"type":"string"},"age":{"type":"integer"}}})");

    const CompiledSchema* name = schema.property("name");
    REQUIRE(name != nullptr);
    REQUIRE(name->accepts_type(JsonType::String));

    const CompiledSchema* age = schema.property("age");
    REQUIRE(age != nullptr);
    REQUIRE(age->accepts_type(JsonType::Number));

    REQUIRE(schema.property("missing") == nullptr);
}

TEST_CASE("CompiledSchema parses items for array schemas", "[schema]") {
    CompiledSchema schema = CompiledSchema::parse(R"({"type":"array","items":{"type":"number"}})");
    const CompiledSchema* items = schema.items();
    REQUIRE(items != nullptr);
    REQUIRE(items->accepts_type(JsonType::Number));
}

TEST_CASE("CompiledSchema parses enum", "[schema]") {
    CompiledSchema schema = CompiledSchema::parse(R"({"enum":["active","inactive"]})");
    REQUIRE(schema.has_enum());
    REQUIRE(schema.enum_values().size() == 2);
    REQUIRE(schema.enum_values()[0].as_string() == "active");
}

TEST_CASE("CompiledSchema::parse rejects malformed JSON", "[schema]") {
    REQUIRE_THROWS_AS(CompiledSchema::parse("{not json"), ParseError);
}

TEST_CASE("CompiledSchema::parse rejects an unknown type name", "[schema]") {
    REQUIRE_THROWS_AS(CompiledSchema::parse(R"({"type":"weird"})"), SchemaError);
}

TEST_CASE("CompiledSchema::parse rejects unsupported keywords", "[schema]") {
    REQUIRE_THROWS_AS(CompiledSchema::parse(R"({"$ref":"#/definitions/x"})"), SchemaError);
    REQUIRE_THROWS_AS(CompiledSchema::parse(R"({"allOf":[]})"), SchemaError);
}

TEST_CASE("Repairer::builder().schema() compiles once at build() and fails fast on bad schema", "[schema]") {
    REQUIRE_THROWS_AS(Repairer::builder().schema("{not json").build(), ParseError);
}

TEST_CASE("Repairer with a schema still repairs well-formed JSON normally", "[schema]") {
    Repairer repairer = Repairer::builder().schema(R"({"type":"object"})").build();
    RepairResult result = repairer.repair(R"({"a":1})");
    REQUIRE(result.value.find("a")->as_number() == 1.0);
}

TEST_CASE("schema-guided repair fills a dangling object value with a type-appropriate default", "[schema]") {
    Repairer repairer = Repairer::builder()
                             .schema(R"({
                                 "type": "object",
                                 "properties": {
                                     "name": {"type": "string"},
                                     "age": {"type": "integer"},
                                     "active": {"type": "boolean"},
                                     "tags": {"type": "array"},
                                     "meta": {"type": "object"}
                                 }
                             })")
                             .build();

    REQUIRE(repairer.repair(R"({"name":"Ada","age":)").value.find("age")->as_number() == 0.0);
    REQUIRE(repairer.repair(R"({"active":)").value.find("active")->as_boolean() == false);
    REQUIRE(repairer.repair(R"({"tags":)").value.find("tags")->as_array().empty());
    REQUIRE(repairer.repair(R"({"meta":)").value.find("meta")->as_object().empty());
    REQUIRE(repairer.repair(R"({"name":)").value.find("name")->as_string().empty());
}

TEST_CASE("schema-guided repair prefers the first enum value as the default", "[schema]") {
    Repairer repairer = Repairer::builder()
                             .schema(R"({"properties":{"status":{"enum":["active","inactive"]}}})")
                             .build();
    RepairResult result = repairer.repair(R"({"status":)");
    REQUIRE(result.value.find("status")->as_string() == "active");
}

TEST_CASE("without a schema, a dangling object value falls back to null", "[schema]") {
    Repairer repairer = Repairer::builder().build();
    RepairResult result = repairer.repair(R"({"age":)");
    REQUIRE(result.value.find("age")->is_null());
}

TEST_CASE("a dangling value for a property not in the schema also falls back to null", "[schema]") {
    Repairer repairer = Repairer::builder().schema(R"({"properties":{"name":{"type":"string"}}})").build();
    RepairResult result = repairer.repair(R"({"unlisted":)");
    REQUIRE(result.value.find("unlisted")->is_null());
}

TEST_CASE("CompiledSchema parses an explicit default", "[schema]") {
    CompiledSchema schema = CompiledSchema::parse(R"({"type":"string","default":"unknown"})");
    REQUIRE(schema.has_default());
    REQUIRE(schema.default_value().as_string() == "unknown");
}

TEST_CASE("CompiledSchema with no default reports has_default() false", "[schema]") {
    CompiledSchema schema = CompiledSchema::parse(R"({"type":"string"})");
    REQUIRE_FALSE(schema.has_default());
}

TEST_CASE("CompiledSchema parses x-no-guess", "[schema]") {
    CompiledSchema with_flag = CompiledSchema::parse(R"({"x-no-guess":true})");
    REQUIRE(with_flag.no_guess());

    CompiledSchema without_flag = CompiledSchema::parse(R"({})");
    REQUIRE_FALSE(without_flag.no_guess());
}

TEST_CASE("CompiledSchema::parse rejects a non-boolean x-no-guess", "[schema]") {
    REQUIRE_THROWS_AS(CompiledSchema::parse(R"({"x-no-guess":"yes"})"), SchemaError);
}

TEST_CASE("schema-guided repair prefers an explicit default over the first enum value", "[schema]") {
    Repairer repairer = Repairer::builder()
                             .schema(R"({
                                 "properties": {
                                     "status": {"enum": ["accepted", "rejected"], "default": "rejected"}
                                 }
                             })")
                             .build();
    RepairResult result = repairer.repair(R"({"status":)");
    REQUIRE(result.value.find("status")->as_string() == "rejected");
}

TEST_CASE("schema-guided repair prefers an explicit default over a type-based default", "[schema]") {
    Repairer repairer = Repairer::builder()
                             .schema(R"({"properties":{"age":{"type":"integer","default":21}}})")
                             .build();
    RepairResult result = repairer.repair(R"({"age":)");
    REQUIRE(result.value.find("age")->as_number() == 21.0);
}

TEST_CASE("x-no-guess refuses to fabricate a value for a marked property", "[schema]") {
    Repairer repairer = Repairer::builder()
                             .schema(R"({
                                 "properties": {
                                     "status": {"enum": ["accepted", "rejected"], "x-no-guess": true}
                                 }
                             })")
                             .build();
    REQUIRE_THROWS_AS(repairer.repair(R"({"status":)"), ParseError);
}

TEST_CASE("has_fabricated_value is true when MissingValueRule invents a value", "[schema]") {
    // `{"age":` needs two repairs (fill the dangling value, then close the
    // still-missing brace) — has_fabricated_value only cares whether one of
    // them invented a value, not the total repair count.
    Repairer repairer = Repairer::builder().schema(R"({"properties":{"age":{"type":"integer"}}})").build();
    RepairResult result = repairer.repair(R"({"age":)");
    REQUIRE(result.has_fabricated_value);
    REQUIRE(result.value.find("age")->as_number() == 0.0);

    const bool any_missing_value_note =
        std::any_of(result.repairs.begin(), result.repairs.end(),
                    [](const RepairNote& note) { return note.kind == AnomalyKind::MissingValue; });
    REQUIRE(any_missing_value_note);
}

TEST_CASE("has_fabricated_value is false when repair only fixes syntax", "[schema]") {
    Repairer repairer = Repairer::builder().build();
    RepairResult result = repairer.repair(R"({"a":1,})"); // trailing comma only
    REQUIRE(result.was_malformed);
    REQUIRE_FALSE(result.has_fabricated_value);
    REQUIRE(result.repairs[0].kind == AnomalyKind::TrailingComma);
}

TEST_CASE("has_fabricated_value is false for already well-formed input", "[schema]") {
    Repairer repairer = Repairer::builder().build();
    RepairResult result = repairer.repair(R"({"a":1})");
    REQUIRE_FALSE(result.has_fabricated_value);
    REQUIRE(result.repairs.empty());
}

TEST_CASE("x-no-guess only refuses the marked property, not others in the same document", "[schema]") {
    Repairer repairer = Repairer::builder()
                             .schema(R"({
                                 "properties": {
                                     "status": {"enum": ["accepted", "rejected"], "x-no-guess": true},
                                     "name": {"type": "string"}
                                 }
                             })")
                             .build();
    RepairResult result = repairer.repair(R"({"name":)");
    REQUIRE(result.value.find("name")->as_string().empty());
}
