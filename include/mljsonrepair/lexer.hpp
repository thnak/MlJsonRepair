#pragma once

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "mljsonrepair/anomaly.hpp"
#include "mljsonrepair/simd/classify.hpp"
#include "mljsonrepair/value.hpp"

namespace mljsonrepair {

// Thrown by the Phase 1 strict lexer/parser on malformed input. Once the
// repair engine (Phase 2) lands, offset() is what turns a caught ParseError
// into the Anomaly the RepairEngine reacts to.
class ParseError : public std::runtime_error {
public:
    ParseError(std::string message, std::size_t offset)
        : std::runtime_error(std::move(message)), offset_(offset) {}

    [[nodiscard]] std::size_t offset() const noexcept { return offset_; }

private:
    std::size_t offset_;
};

enum class TokenType {
    ObjectStart,
    ObjectEnd,
    ArrayStart,
    ArrayEnd,
    Colon,
    Comma,
    String,
    Number,
    True,
    False,
    Null,
    EndOfInput,
};

struct Token {
    TokenType type;
    ByteRange range;
    std::string text; // decoded text for String tokens; raw text for Number tokens
};

// Tokenizes JSON text into a flat token stream using SIMD-classified
// structural byte indices (see simd/classify.hpp) to find structural
// characters and string boundaries without a per-byte switch for every
// character. Malformed input throws ParseError; permissive anomaly-tagging
// lands in Phase 2.
class Lexer {
public:
    explicit Lexer(std::string_view text);

    [[nodiscard]] std::vector<Token> tokenize();

private:
    Token scan_string();
    Token scan_number();
    Token scan_keyword();

    std::string_view text_;
    std::vector<simd::ByteClass> classes_;
    std::size_t pos_ = 0;
};

// Parses well-formed JSON text into a JsonValue. Throws ParseError on
// malformed input. The iterative repair loop (Phase 2) and schema-guided
// disambiguation (Phase 4) are layered on top of this via Repairer.
[[nodiscard]] JsonValue parse_strict(std::string_view text);

} // namespace mljsonrepair
