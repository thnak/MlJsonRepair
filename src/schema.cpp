#include "mljsonrepair/schema.hpp"

#include <array>

#include "mljsonrepair/lexer.hpp"

namespace mljsonrepair {

namespace {

// Bounds from_value's recursion over nested "properties"/"items" schema
// documents so a deeply nested schema fails with a SchemaError instead of
// exhausting the call stack.
constexpr int kMaxSchemaDepth = 512;

SchemaType parse_type_name(const std::string& name) {
    if (name == "null") return SchemaType::Null;
    if (name == "boolean") return SchemaType::Boolean;
    if (name == "number") return SchemaType::Number;
    if (name == "integer") return SchemaType::Integer;
    if (name == "string") return SchemaType::String;
    if (name == "array") return SchemaType::Array;
    if (name == "object") return SchemaType::Object;
    throw SchemaError("unknown schema type '" + name + "'");
}

} // namespace

CompiledSchema CompiledSchema::from_value(const JsonValue& value, int depth) {
    if (depth > kMaxSchemaDepth) {
        throw SchemaError("schema exceeds maximum nesting depth");
    }
    if (!value.is_object()) {
        throw SchemaError("schema node must be a JSON object");
    }

    static constexpr std::array<std::string_view, 5> unsupported_keywords{
        "$ref", "allOf", "anyOf", "oneOf", "not",
    };
    for (std::string_view keyword : unsupported_keywords) {
        if (value.find(keyword) != nullptr) {
            throw SchemaError("schema keyword '" + std::string(keyword) + "' is not supported by this subset");
        }
    }

    CompiledSchema schema;

    if (const JsonValue* type = value.find("type")) {
        if (type->is_string()) {
            schema.types_.push_back(parse_type_name(type->as_string()));
        } else if (type->is_array()) {
            for (const JsonValue& entry : type->as_array()) {
                if (!entry.is_string()) {
                    throw SchemaError("schema 'type' array entries must be strings");
                }
                schema.types_.push_back(parse_type_name(entry.as_string()));
            }
        } else {
            throw SchemaError("schema 'type' must be a string or array of strings");
        }
    }

    if (const JsonValue* required = value.find("required")) {
        if (!required->is_array()) {
            throw SchemaError("schema 'required' must be an array of strings");
        }
        for (const JsonValue& entry : required->as_array()) {
            if (!entry.is_string()) {
                throw SchemaError("schema 'required' entries must be strings");
            }
            schema.required_.push_back(entry.as_string());
        }
    }

    if (const JsonValue* properties = value.find("properties")) {
        if (!properties->is_object()) {
            throw SchemaError("schema 'properties' must be an object");
        }
        for (const auto& [key, sub_schema_value] : properties->as_object()) {
            schema.properties_.emplace_back(
                key, std::make_shared<CompiledSchema>(from_value(sub_schema_value, depth + 1)));
        }
    }

    if (const JsonValue* items = value.find("items")) {
        schema.items_ = std::make_shared<CompiledSchema>(from_value(*items, depth + 1));
    }

    if (const JsonValue* enum_values = value.find("enum")) {
        if (!enum_values->is_array()) {
            throw SchemaError("schema 'enum' must be an array");
        }
        schema.enum_values_ = enum_values->as_array();
    }

    if (const JsonValue* default_value = value.find("default")) {
        schema.default_value_ = *default_value;
    }

    if (const JsonValue* no_guess = value.find("x-no-guess")) {
        if (!no_guess->is_boolean()) {
            throw SchemaError("schema 'x-no-guess' must be a boolean");
        }
        schema.no_guess_ = no_guess->as_boolean();
    }

    return schema;
}

CompiledSchema CompiledSchema::parse(std::string_view json_schema_text) {
    return from_value(parse_strict(json_schema_text));
}

const std::vector<SchemaType>& CompiledSchema::types() const noexcept {
    return types_;
}

bool CompiledSchema::accepts_type(JsonType type) const noexcept {
    if (types_.empty()) {
        return true;
    }
    for (SchemaType schema_type : types_) {
        switch (schema_type) {
            case SchemaType::Null:
                if (type == JsonType::Null) return true;
                break;
            case SchemaType::Boolean:
                if (type == JsonType::Boolean) return true;
                break;
            case SchemaType::Number:
            case SchemaType::Integer:
                if (type == JsonType::Number) return true;
                break;
            case SchemaType::String:
                if (type == JsonType::String) return true;
                break;
            case SchemaType::Array:
                if (type == JsonType::Array) return true;
                break;
            case SchemaType::Object:
                if (type == JsonType::Object) return true;
                break;
        }
    }
    return false;
}

const std::vector<std::string>& CompiledSchema::required() const noexcept {
    return required_;
}

const CompiledSchema* CompiledSchema::property(std::string_view name) const noexcept {
    for (const auto& [key, sub_schema] : properties_) {
        if (key == name) {
            return sub_schema.get();
        }
    }
    return nullptr;
}

const CompiledSchema* CompiledSchema::items() const noexcept {
    return items_.get();
}

bool CompiledSchema::has_enum() const noexcept {
    return !enum_values_.empty();
}

const std::vector<JsonValue>& CompiledSchema::enum_values() const noexcept {
    return enum_values_;
}

bool CompiledSchema::has_default() const noexcept {
    return default_value_.has_value();
}

const JsonValue& CompiledSchema::default_value() const noexcept {
    return *default_value_;
}

bool CompiledSchema::no_guess() const noexcept {
    return no_guess_;
}

} // namespace mljsonrepair
