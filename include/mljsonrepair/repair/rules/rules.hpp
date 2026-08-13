#pragma once

#include <memory>
#include <vector>

#include "mljsonrepair/repair/rule.hpp"

namespace mljsonrepair {

// Closes a string left open when the buffer ran out mid-string (fires on
// the lexer's "unterminated string" error, which by construction always
// means the string ran to the literal end of text).
class UnterminatedStringRule final : public RepairRule {
public:
    [[nodiscard]] AnomalyKind kind() const noexcept override;
    [[nodiscard]] std::optional<CandidateFix> try_fix(const RuleContext& ctx) const override;
};

// Converts a Python/JS-style 'single-quoted' string into a valid
// "double-quoted" one.
class SingleQuotedStringRule final : public RepairRule {
public:
    [[nodiscard]] AnomalyKind kind() const noexcept override;
    [[nodiscard]] std::optional<CandidateFix> try_fix(const RuleContext& ctx) const override;
};

// Removes a comma immediately followed (modulo whitespace) by a closing
// '}' or ']'.
class TrailingCommaRule final : public RepairRule {
public:
    [[nodiscard]] AnomalyKind kind() const noexcept override;
    [[nodiscard]] std::optional<CandidateFix> try_fix(const RuleContext& ctx) const override;
};

// Fills a dangling object value (a key whose colon is immediately followed
// by end-of-input, e.g. `{"a":1,"b":`) with a default — looked up in the
// schema's root-level `properties[key]` when a schema is configured (using
// the property's explicit `default` if it has one, else its first `enum`
// value, else its first listed type), or `null` otherwise. No rule based on
// bracket balancing or comma trimming can repair this pattern: there is no
// value to complete, only one to invent, which is exactly the kind of
// ambiguity schema-awareness exists to resolve. Deliberately only resolves
// root-level property names, not full nested paths. A property marked
// `"x-no-guess": true` is never filled — try_fix() declines instead, so the
// repair loop reports failure rather than fabricating a value for it.
class MissingValueRule final : public RepairRule {
public:
    [[nodiscard]] AnomalyKind kind() const noexcept override;
    [[nodiscard]] std::optional<CandidateFix> try_fix(const RuleContext& ctx) const override;
};

// Appends whatever closing brackets/braces are needed when input runs out
// while still inside an open object/array (a bracket-matching scan over the
// whole buffer, skipping string contents).
class UnbalancedBracketsRule final : public RepairRule {
public:
    [[nodiscard]] AnomalyKind kind() const noexcept override;
    [[nodiscard]] std::optional<CandidateFix> try_fix(const RuleContext& ctx) const override;
};

// Discards trailing content left over after a complete JSON value has
// already been parsed (stray prose, a closing markdown fence, etc.).
class TrailingGarbageRule final : public RepairRule {
public:
    [[nodiscard]] AnomalyKind kind() const noexcept override;
    [[nodiscard]] std::optional<CandidateFix> try_fix(const RuleContext& ctx) const override;
};

// Normalizes Python literals True/False/None to JSON true/false/null.
class PythonLiteralRule final : public RepairRule {
public:
    [[nodiscard]] AnomalyKind kind() const noexcept override;
    [[nodiscard]] std::optional<CandidateFix> try_fix(const RuleContext& ctx) const override;
};

// Quotes a bare identifier used as an object key, e.g. `{name: "Ada"}`.
class UnquotedKeyRule final : public RepairRule {
public:
    [[nodiscard]] AnomalyKind kind() const noexcept override;
    [[nodiscard]] std::optional<CandidateFix> try_fix(const RuleContext& ctx) const override;
};

// Strips a leading Markdown code fence (e.g. "```json\n") wrapping the
// JSON document.
class MarkdownFenceOpenRule final : public RepairRule {
public:
    [[nodiscard]] AnomalyKind kind() const noexcept override;
    [[nodiscard]] std::optional<CandidateFix> try_fix(const RuleContext& ctx) const override;
};

// Strips a `// line` or `/* block */` comment, neither of which are valid
// JSON but are common in LLM output.
class CommentRule final : public RepairRule {
public:
    [[nodiscard]] AnomalyKind kind() const noexcept override;
    [[nodiscard]] std::optional<CandidateFix> try_fix(const RuleContext& ctx) const override;
};

// The built-in rules in priority order (most specific/safe first), as used
// by RepairEngine.
[[nodiscard]] std::vector<std::unique_ptr<RepairRule>> default_rules();

} // namespace mljsonrepair
