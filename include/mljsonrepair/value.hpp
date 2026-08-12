#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace mljsonrepair {

class JsonValue;

using JsonArray = std::vector<JsonValue>;
// Insertion-ordered key/value pairs (not a map) so parsed LLM output
// round-trips in the order the model produced it.
using JsonObject = std::vector<std::pair<std::string, JsonValue>>;

enum class JsonType {
    Null,
    Boolean,
    Number,
    String,
    Array,
    Object,
};

class JsonValue {
public:
    JsonValue() noexcept;
    JsonValue(std::nullptr_t) noexcept;
    JsonValue(bool value) noexcept;
    JsonValue(double value) noexcept;
    JsonValue(std::string value);
    JsonValue(const char* value);
    JsonValue(JsonArray value);
    JsonValue(JsonObject value);

    [[nodiscard]] JsonType type() const noexcept;
    [[nodiscard]] bool is_null() const noexcept;
    [[nodiscard]] bool is_boolean() const noexcept;
    [[nodiscard]] bool is_number() const noexcept;
    [[nodiscard]] bool is_string() const noexcept;
    [[nodiscard]] bool is_array() const noexcept;
    [[nodiscard]] bool is_object() const noexcept;

    [[nodiscard]] bool as_boolean() const;
    [[nodiscard]] double as_number() const;
    [[nodiscard]] const std::string& as_string() const;
    [[nodiscard]] const JsonArray& as_array() const;
    [[nodiscard]] const JsonObject& as_object() const;

    // Returns the value for `key` in an object, or nullptr if this isn't an
    // object or the key is absent.
    [[nodiscard]] const JsonValue* find(std::string_view key) const noexcept;

    // Serializes to compact JSON text (no extraneous whitespace).
    [[nodiscard]] std::string dump() const;

    [[nodiscard]] bool operator==(const JsonValue& other) const;

private:
    std::variant<std::nullptr_t, bool, double, std::string, JsonArray, JsonObject> storage_;
};

} // namespace mljsonrepair
