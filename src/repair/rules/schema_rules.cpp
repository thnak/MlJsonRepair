#include <cctype>

#include "mljsonrepair/repair/rules/rules.hpp"
#include "mljsonrepair/schema.hpp"

namespace mljsonrepair {

namespace {

std::string default_literal_for(const CompiledSchema* schema) {
    if (schema == nullptr) {
        return "null";
    }
    if (schema->has_enum()) {
        return schema->enum_values().front().dump();
    }
    const std::vector<SchemaType>& types = schema->types();
    if (types.empty()) {
        return "null";
    }
    switch (types.front()) {
        case SchemaType::Null: return "null";
        case SchemaType::Boolean: return "false";
        case SchemaType::Number:
        case SchemaType::Integer: return "0";
        case SchemaType::String: return "\"\"";
        case SchemaType::Array: return "[]";
        case SchemaType::Object: return "{}";
    }
    return "null";
}

} // namespace

AnomalyKind MissingValueRule::kind() const noexcept {
    return AnomalyKind::MissingValue;
}

std::optional<CandidateFix> MissingValueRule::try_fix(const RuleContext& ctx) const {
    if (ctx.error_offset != ctx.text.size() || ctx.error_message != "expected a value") {
        return std::nullopt;
    }

    // Require the last non-whitespace character before the failure to be a
    // ':' — otherwise this isn't a dangling object value (e.g. a trailing
    // comma in an array at EOF is a different, already-handled pattern).
    std::size_t colon = ctx.text.size();
    while (colon > 0 && std::isspace(static_cast<unsigned char>(ctx.text[colon - 1]))) {
        --colon;
    }
    if (colon == 0 || ctx.text[colon - 1] != ':') {
        return std::nullopt;
    }

    // Walk back over the key's closing quote to its opening quote. This is
    // a best-effort raw-text scan (doesn't unescape the key), not a real
    // parse — good enough to name the key for a schema property lookup.
    std::size_t key_end = colon - 1;
    while (key_end > 0 && std::isspace(static_cast<unsigned char>(ctx.text[key_end - 1]))) {
        --key_end;
    }
    if (key_end == 0 || ctx.text[key_end - 1] != '"') {
        return std::nullopt;
    }
    std::size_t key_start = key_end - 1;
    while (key_start > 0 && ctx.text[key_start - 1] != '"') {
        --key_start;
    }
    if (key_start == 0) {
        return std::nullopt;
    }

    const std::string_view key = ctx.text.substr(key_start, key_end - 1 - key_start);
    const CompiledSchema* property_schema = ctx.schema != nullptr ? ctx.schema->property(key) : nullptr;

    return CandidateFix{
        ByteRange{ctx.text.size(), ctx.text.size()},
        default_literal_for(property_schema),
        "filled missing value for \"" + std::string(key) + "\" (" +
            (property_schema != nullptr ? "schema-guided default" : "null default") + ")",
    };
}

} // namespace mljsonrepair
