#include "mljsonrepair/repair/rules/rules.hpp"

namespace mljsonrepair {

AnomalyKind UnterminatedStringRule::kind() const noexcept {
    return AnomalyKind::UnterminatedString;
}

std::optional<CandidateFix> UnterminatedStringRule::try_fix(const RuleContext& ctx) const {
    if (ctx.error_message != "unterminated string") {
        return std::nullopt;
    }
    return CandidateFix{
        ByteRange{ctx.text.size(), ctx.text.size()},
        "\"",
        "closed unterminated string at end of input",
    };
}

AnomalyKind SingleQuotedStringRule::kind() const noexcept {
    return AnomalyKind::SingleQuotedString;
}

std::optional<CandidateFix> SingleQuotedStringRule::try_fix(const RuleContext& ctx) const {
    if (ctx.error_offset >= ctx.text.size() || ctx.text[ctx.error_offset] != '\'') {
        return std::nullopt;
    }

    const std::size_t start = ctx.error_offset;
    std::size_t pos = start + 1;
    std::string decoded;
    while (pos < ctx.text.size()) {
        const char c = ctx.text[pos];
        if (c == '\'') {
            ++pos;
            break;
        }
        if (c == '\\' && pos + 1 < ctx.text.size()) {
            const char next = ctx.text[pos + 1];
            if (next == '\'') {
                // No longer needs escaping once re-quoted with double quotes.
                decoded.push_back('\'');
            } else {
                decoded.push_back(c);
                decoded.push_back(next);
            }
            pos += 2;
            continue;
        }
        if (c == '"') {
            decoded += "\\\"";
            ++pos;
            continue;
        }
        decoded.push_back(c);
        ++pos;
    }

    std::string replacement = "\"" + decoded + "\"";
    return CandidateFix{
        ByteRange{start, pos},
        std::move(replacement),
        "converted single-quoted string to double-quoted",
    };
}

} // namespace mljsonrepair
