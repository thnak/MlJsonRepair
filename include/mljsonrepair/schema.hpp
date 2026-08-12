#pragma once

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "mljsonrepair/value.hpp"

namespace mljsonrepair {

// Thrown by CompiledSchema::parse() when the schema document itself is
// malformed JSON, or uses a construct this subset doesn't support (e.g.
// $ref, allOf/anyOf/oneOf).
class SchemaError : public std::runtime_error {
public:
    explicit SchemaError(std::string message) : std::runtime_error(std::move(message)) {}
};

enum class SchemaType {
    Null,
    Boolean,
    Number,
    Integer,
    String,
    Array,
    Object,
};

// A compiled JSON Schema (subset: type, required, properties, items, enum —
// no $ref/allOf/anyOf/oneOf). Parsed once by RepairerBuilder::build(), then
// immutable and cheaply shareable for the lifetime of a Repairer, so schema
// compilation cost is paid exactly once no matter how many times repair()
// is called.
class CompiledSchema {
public:
    [[nodiscard]] static CompiledSchema parse(std::string_view json_schema_text);

    // Empty means no "type" constraint (any type accepted).
    [[nodiscard]] const std::vector<SchemaType>& types() const noexcept;
    [[nodiscard]] bool accepts_type(JsonType type) const noexcept;

    [[nodiscard]] const std::vector<std::string>& required() const noexcept;
    [[nodiscard]] const CompiledSchema* property(std::string_view name) const noexcept;
    [[nodiscard]] const CompiledSchema* items() const noexcept;

    [[nodiscard]] bool has_enum() const noexcept;
    [[nodiscard]] const std::vector<JsonValue>& enum_values() const noexcept;

private:
    CompiledSchema() = default;
    static CompiledSchema from_value(const JsonValue& value, int depth = 0);

    std::vector<SchemaType> types_;
    std::vector<std::string> required_;
    std::vector<std::pair<std::string, std::shared_ptr<CompiledSchema>>> properties_;
    std::shared_ptr<CompiledSchema> items_;
    std::vector<JsonValue> enum_values_;
};

} // namespace mljsonrepair
