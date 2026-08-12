#include <cctype>

#include "mljsonrepair/lexer.hpp"
#include "mljsonrepair/repair/rules/rules.hpp"

namespace mljsonrepair {

AnomalyKind TrailingCommaRule::kind() const noexcept {
    return AnomalyKind::TrailingComma;
}

std::optional<CandidateFix> TrailingCommaRule::try_fix(const RuleContext& ctx) const {
    if (ctx.error_offset >= ctx.text.size()) {
        return std::nullopt;
    }
    const char closer = ctx.text[ctx.error_offset];
    if (closer != '}' && closer != ']') {
        return std::nullopt;
    }

    std::size_t i = ctx.error_offset;
    while (i > 0 && std::isspace(static_cast<unsigned char>(ctx.text[i - 1]))) {
        --i;
    }
    if (i == 0 || ctx.text[i - 1] != ',') {
        return std::nullopt;
    }
    const std::size_t comma_offset = i - 1;

    return CandidateFix{
        ByteRange{comma_offset, comma_offset + 1},
        "",
        std::string("removed trailing comma before closing '") + closer + "'",
    };
}

AnomalyKind UnbalancedBracketsRule::kind() const noexcept {
    return AnomalyKind::MissingClosingBracket;
}

std::optional<CandidateFix> UnbalancedBracketsRule::try_fix(const RuleContext& ctx) const {
    if (ctx.error_offset != ctx.text.size()) {
        return std::nullopt;
    }

    std::string stack;
    bool in_string = false;
    bool escape = false;
    for (char c : ctx.text) {
        if (in_string) {
            if (escape) {
                escape = false;
            } else if (c == '\\') {
                escape = true;
            } else if (c == '"') {
                in_string = false;
            }
            continue;
        }
        switch (c) {
            case '"':
                in_string = true;
                break;
            case '{':
            case '[':
                stack.push_back(c);
                break;
            case '}':
                if (!stack.empty() && stack.back() == '{') {
                    stack.pop_back();
                }
                break;
            case ']':
                if (!stack.empty() && stack.back() == '[') {
                    stack.pop_back();
                }
                break;
            default:
                break;
        }
    }

    if (stack.empty()) {
        return std::nullopt;
    }

    std::string closers;
    for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
        closers.push_back(*it == '{' ? '}' : ']');
    }

    return CandidateFix{
        ByteRange{ctx.text.size(), ctx.text.size()},
        std::move(closers),
        "appended missing closing bracket(s)/brace(s)",
    };
}

AnomalyKind TrailingGarbageRule::kind() const noexcept {
    return AnomalyKind::UnexpectedCharacter;
}

std::optional<CandidateFix> TrailingGarbageRule::try_fix(const RuleContext& ctx) const {
    // Rather than matching a specific error message (a plain "expected end
    // of input" only happens when the trailing content still lexes cleanly;
    // trailing prose containing e.g. an apostrophe fails at the lexer stage
    // instead, as "unexpected character"), check directly: does everything
    // before the error already form a complete, valid document on its own?
    if (ctx.error_offset == 0 || ctx.error_offset >= ctx.text.size()) {
        return std::nullopt;
    }
    try {
        (void)parse_strict(ctx.text.substr(0, ctx.error_offset));
    } catch (const ParseError&) {
        return std::nullopt;
    }
    return CandidateFix{
        ByteRange{ctx.error_offset, ctx.text.size()},
        "",
        "discarded trailing content after the first complete JSON value",
    };
}

} // namespace mljsonrepair
