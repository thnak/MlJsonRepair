#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace mljsonrepair {

// The shared model connecting the lexer, repair rules, and schema (Phase 2+):
// the lexer emits Anomaly values instead of throwing on malformed input,
// RepairRules consume them to propose CandidateFixes, and a schema (when
// present) is just another Anomaly -> ranked-candidate-fixes resolver
// plugged into the same pipeline rather than a special case.
enum class AnomalyKind {
    UnterminatedString,
    UnexpectedCharacter,
    MissingClosingBracket,
    MissingClosingBrace,
    TrailingComma,
    UnquotedKey,
    SingleQuotedString,
    PythonLiteral,
    MarkdownFence,
    CommentToken,
    TruncatedToken,
    MissingValue,
};

struct ByteRange {
    std::size_t begin = 0;
    std::size_t end = 0; // exclusive
};

struct CandidateFix {
    ByteRange range;
    std::string replacement;
    std::string description;
};

struct Anomaly {
    AnomalyKind kind;
    ByteRange range;
    std::string json_pointer_path; // path to the enclosing value, e.g. "/items/2"
    std::vector<CandidateFix> candidate_fixes;
};

} // namespace mljsonrepair
