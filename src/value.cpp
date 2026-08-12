#include "mljsonrepair/value.hpp"

#include <format>
#include <stdexcept>

namespace mljsonrepair {

JsonValue::JsonValue() noexcept : storage_(nullptr) {}
JsonValue::JsonValue(std::nullptr_t) noexcept : storage_(nullptr) {}
JsonValue::JsonValue(bool value) noexcept : storage_(std::in_place_type<bool>, value) {}
JsonValue::JsonValue(double value) noexcept : storage_(std::in_place_type<double>, value) {}
JsonValue::JsonValue(std::string value)
    : storage_(std::in_place_type<std::string>, std::move(value)) {}
JsonValue::JsonValue(const char* value)
    : storage_(std::in_place_type<std::string>, value) {}
JsonValue::JsonValue(JsonArray value)
    : storage_(std::in_place_type<JsonArray>, std::move(value)) {}
JsonValue::JsonValue(JsonObject value)
    : storage_(std::in_place_type<JsonObject>, std::move(value)) {}

JsonType JsonValue::type() const noexcept {
    switch (storage_.index()) {
        case 0: return JsonType::Null;
        case 1: return JsonType::Boolean;
        case 2: return JsonType::Number;
        case 3: return JsonType::String;
        case 4: return JsonType::Array;
        default: return JsonType::Object;
    }
}

bool JsonValue::is_null() const noexcept { return std::holds_alternative<std::nullptr_t>(storage_); }
bool JsonValue::is_boolean() const noexcept { return std::holds_alternative<bool>(storage_); }
bool JsonValue::is_number() const noexcept { return std::holds_alternative<double>(storage_); }
bool JsonValue::is_string() const noexcept { return std::holds_alternative<std::string>(storage_); }
bool JsonValue::is_array() const noexcept { return std::holds_alternative<JsonArray>(storage_); }
bool JsonValue::is_object() const noexcept { return std::holds_alternative<JsonObject>(storage_); }

bool JsonValue::as_boolean() const { return std::get<bool>(storage_); }
double JsonValue::as_number() const { return std::get<double>(storage_); }
const std::string& JsonValue::as_string() const { return std::get<std::string>(storage_); }
const JsonArray& JsonValue::as_array() const { return std::get<JsonArray>(storage_); }
const JsonObject& JsonValue::as_object() const { return std::get<JsonObject>(storage_); }

const JsonValue* JsonValue::find(std::string_view key) const noexcept {
    const auto* object = std::get_if<JsonObject>(&storage_);
    if (object == nullptr) {
        return nullptr;
    }
    for (const auto& [member_key, member_value] : *object) {
        if (member_key == key) {
            return &member_value;
        }
    }
    return nullptr;
}

bool JsonValue::operator==(const JsonValue& other) const {
    return storage_ == other.storage_;
}

namespace {

// Bounds dump_value's recursion over nested arrays/objects so a deeply
// nested JsonValue (however it was constructed) fails with an exception
// instead of exhausting the call stack.
constexpr int kMaxDumpDepth = 512;

void dump_string(const std::string& text, std::string& out) {
    out.push_back('"');
    for (char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    out += std::format("\\u{:04x}", static_cast<unsigned>(static_cast<unsigned char>(c)));
                } else {
                    out.push_back(c);
                }
        }
    }
    out.push_back('"');
}

void dump_value(const JsonValue& value, std::string& out, int depth) {
    if (depth > kMaxDumpDepth) {
        throw std::runtime_error("JsonValue::dump: exceeded maximum nesting depth");
    }
    switch (value.type()) {
        case JsonType::Null:
            out += "null";
            break;
        case JsonType::Boolean:
            out += value.as_boolean() ? "true" : "false";
            break;
        case JsonType::Number:
            out += std::format("{}", value.as_number());
            break;
        case JsonType::String:
            dump_string(value.as_string(), out);
            break;
        case JsonType::Array: {
            out.push_back('[');
            const JsonArray& items = value.as_array();
            for (std::size_t i = 0; i < items.size(); ++i) {
                if (i != 0) {
                    out.push_back(',');
                }
                dump_value(items[i], out, depth + 1);
            }
            out.push_back(']');
            break;
        }
        case JsonType::Object: {
            out.push_back('{');
            const JsonObject& members = value.as_object();
            for (std::size_t i = 0; i < members.size(); ++i) {
                if (i != 0) {
                    out.push_back(',');
                }
                dump_string(members[i].first, out);
                out.push_back(':');
                dump_value(members[i].second, out, depth + 1);
            }
            out.push_back('}');
            break;
        }
    }
}

} // namespace

std::string JsonValue::dump() const {
    std::string out;
    dump_value(*this, out, 0);
    return out;
}

} // namespace mljsonrepair
