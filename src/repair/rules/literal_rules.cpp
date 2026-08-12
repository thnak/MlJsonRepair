#include <array>
#include <cctype>

#include "mljsonrepair/repair/rules/rules.hpp"

namespace mljsonrepair {

AnomalyKind PythonLiteralRule::kind() const noexcept {
    return AnomalyKind::PythonLiteral;
}

std::optional<CandidateFix> PythonLiteralRule::try_fix(const RuleContext& ctx) const {
    struct Mapping {
        std::string_view word;
        std::string_view replacement;
    };
    static constexpr std::array<Mapping, 3> mappings{{
        {"True", "true"},
        {"False", "false"},
        {"None", "null"},
    }};

    for (const auto& mapping : mappings) {
        if (ctx.error_offset + mapping.word.size() > ctx.text.size()) {
            continue;
        }
        if (ctx.text.substr(ctx.error_offset, mapping.word.size()) != mapping.word) {
            continue;
        }
        const std::size_t end = ctx.error_offset + mapping.word.size();
        const bool boundary_ok = end == ctx.text.size() ||
            !(std::isalnum(static_cast<unsigned char>(ctx.text[end])) || ctx.text[end] == '_');
        if (!boundary_ok) {
            continue;
        }
        return CandidateFix{
            ByteRange{ctx.error_offset, end},
            std::string(mapping.replacement),
            "normalized Python literal to JSON",
        };
    }
    return std::nullopt;
}

AnomalyKind UnquotedKeyRule::kind() const noexcept {
    return AnomalyKind::UnquotedKey;
}

std::optional<CandidateFix> UnquotedKeyRule::try_fix(const RuleContext& ctx) const {
    if (ctx.error_offset >= ctx.text.size()) {
        return std::nullopt;
    }
    const char first = ctx.text[ctx.error_offset];
    if (!(std::isalpha(static_cast<unsigned char>(first)) || first == '_' || first == '$')) {
        return std::nullopt;
    }

    std::size_t end = ctx.error_offset + 1;
    while (end < ctx.text.size() &&
           (std::isalnum(static_cast<unsigned char>(ctx.text[end])) || ctx.text[end] == '_' ||
            ctx.text[end] == '$')) {
        ++end;
    }

    std::size_t i = end;
    while (i < ctx.text.size() && std::isspace(static_cast<unsigned char>(ctx.text[i]))) {
        ++i;
    }
    if (i >= ctx.text.size() || ctx.text[i] != ':') {
        return std::nullopt;
    }

    std::string identifier(ctx.text.substr(ctx.error_offset, end - ctx.error_offset));
    std::string replacement = "\"" + identifier + "\"";
    return CandidateFix{
        ByteRange{ctx.error_offset, end},
        std::move(replacement),
        "quoted bare object key",
    };
}

} // namespace mljsonrepair
