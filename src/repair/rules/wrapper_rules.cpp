#include "mljsonrepair/repair/rules/rules.hpp"

namespace mljsonrepair {

AnomalyKind MarkdownFenceOpenRule::kind() const noexcept {
    return AnomalyKind::MarkdownFence;
}

std::optional<CandidateFix> MarkdownFenceOpenRule::try_fix(const RuleContext& ctx) const {
    if (ctx.text.substr(ctx.error_offset, 3) != "```") {
        return std::nullopt;
    }
    const std::size_t line_end = ctx.text.find('\n', ctx.error_offset);
    const std::size_t remove_end = (line_end == std::string_view::npos) ? ctx.text.size() : line_end + 1;
    return CandidateFix{
        ByteRange{ctx.error_offset, remove_end},
        "",
        "stripped opening markdown code fence",
    };
}

AnomalyKind CommentRule::kind() const noexcept {
    return AnomalyKind::CommentToken;
}

std::optional<CandidateFix> CommentRule::try_fix(const RuleContext& ctx) const {
    if (ctx.error_offset + 1 >= ctx.text.size() || ctx.text[ctx.error_offset] != '/') {
        return std::nullopt;
    }
    const char second = ctx.text[ctx.error_offset + 1];
    if (second == '/') {
        const std::size_t line_end = ctx.text.find('\n', ctx.error_offset);
        const std::size_t end = (line_end == std::string_view::npos) ? ctx.text.size() : line_end;
        return CandidateFix{ByteRange{ctx.error_offset, end}, "", "stripped line comment"};
    }
    if (second == '*') {
        const std::size_t close = ctx.text.find("*/", ctx.error_offset + 2);
        const std::size_t end = (close == std::string_view::npos) ? ctx.text.size() : close + 2;
        return CandidateFix{ByteRange{ctx.error_offset, end}, "", "stripped block comment"};
    }
    return std::nullopt;
}

} // namespace mljsonrepair
