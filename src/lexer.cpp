#include "mljsonrepair/lexer.hpp"

#include <charconv>

namespace mljsonrepair {

namespace {

void append_utf8(std::string& out, char32_t code_point) {
    if (code_point <= 0x7F) {
        out.push_back(static_cast<char>(code_point));
    } else if (code_point <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (code_point >> 6)));
        out.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
    } else if (code_point <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (code_point >> 12)));
        out.push_back(static_cast<char>(0x80 | ((code_point >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (code_point >> 18)));
        out.push_back(static_cast<char>(0x80 | ((code_point >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((code_point >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
    }
}

unsigned hex_digit(char c, std::size_t offset) {
    if (c >= '0' && c <= '9') return static_cast<unsigned>(c - '0');
    if (c >= 'a' && c <= 'f') return static_cast<unsigned>(c - 'a' + 10);
    if (c >= 'A' && c <= 'F') return static_cast<unsigned>(c - 'A' + 10);
    throw ParseError("invalid \\u escape hex digit", offset);
}

unsigned parse_hex4(std::string_view text, std::size_t pos) {
    if (pos + 4 > text.size()) {
        throw ParseError("truncated \\u escape", pos);
    }
    unsigned value = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        value = (value << 4) | hex_digit(text[pos + i], pos + i);
    }
    return value;
}

} // namespace

Lexer::Lexer(std::string_view text) : text_(text), classes_(text.size()) {
    if (!text_.empty()) {
        simd::classify_chunk(text_.data(), text_.size(), classes_.data());
    }
}

Token Lexer::scan_string() {
    const std::size_t start = pos_;
    ++pos_; // consume opening quote
    std::string decoded;
    while (true) {
        if (pos_ >= text_.size()) {
            throw ParseError("unterminated string", start);
        }
        const char c = text_[pos_];
        if (c == '"') {
            ++pos_;
            break;
        }
        if (c == '\\') {
            ++pos_;
            if (pos_ >= text_.size()) {
                throw ParseError("unterminated escape sequence", pos_ - 1);
            }
            const char esc = text_[pos_];
            switch (esc) {
                case '"': decoded.push_back('"'); ++pos_; break;
                case '\\': decoded.push_back('\\'); ++pos_; break;
                case '/': decoded.push_back('/'); ++pos_; break;
                case 'b': decoded.push_back('\b'); ++pos_; break;
                case 'f': decoded.push_back('\f'); ++pos_; break;
                case 'n': decoded.push_back('\n'); ++pos_; break;
                case 'r': decoded.push_back('\r'); ++pos_; break;
                case 't': decoded.push_back('\t'); ++pos_; break;
                case 'u': {
                    ++pos_;
                    unsigned code_unit = parse_hex4(text_, pos_);
                    pos_ += 4;
                    char32_t code_point = code_unit;
                    if (code_unit >= 0xD800 && code_unit <= 0xDBFF &&
                        pos_ + 1 < text_.size() && text_[pos_] == '\\' && text_[pos_ + 1] == 'u') {
                        const std::size_t low_pos = pos_ + 2;
                        const unsigned low = parse_hex4(text_, low_pos);
                        if (low >= 0xDC00 && low <= 0xDFFF) {
                            pos_ = low_pos + 4;
                            code_point = 0x10000 + ((code_unit - 0xD800) << 10) + (low - 0xDC00);
                        }
                    }
                    // Lone surrogates are encoded as-is rather than rejected;
                    // this is a repair library, tolerance is the point.
                    append_utf8(decoded, code_point);
                    break;
                }
                default:
                    throw ParseError("invalid escape character", pos_);
            }
            continue;
        }
        if (static_cast<unsigned char>(c) < 0x20) {
            throw ParseError("unescaped control character in string", pos_);
        }
        decoded.push_back(c);
        ++pos_;
    }
    Token token;
    token.type = TokenType::String;
    token.range = {start, pos_};
    token.text = std::move(decoded);
    return token;
}

Token Lexer::scan_number() {
    const std::size_t start = pos_;
    if (pos_ < text_.size() && text_[pos_] == '-') {
        ++pos_;
    }
    if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') {
        throw ParseError("invalid number", start);
    }
    if (text_[pos_] == '0') {
        ++pos_;
    } else {
        while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
            ++pos_;
        }
    }
    if (pos_ < text_.size() && text_[pos_] == '.') {
        ++pos_;
        if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') {
            throw ParseError("invalid number fraction", pos_);
        }
        while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
            ++pos_;
        }
    }
    if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
        ++pos_;
        if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) {
            ++pos_;
        }
        if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') {
            throw ParseError("invalid number exponent", pos_);
        }
        while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
            ++pos_;
        }
    }
    Token token;
    token.type = TokenType::Number;
    token.range = {start, pos_};
    token.text = std::string(text_.substr(start, pos_ - start));
    return token;
}

Token Lexer::scan_keyword() {
    const std::size_t start = pos_;
    if (text_.compare(pos_, 4, "true") == 0) {
        pos_ += 4;
        return Token{TokenType::True, {start, pos_}, {}};
    }
    if (text_.compare(pos_, 5, "false") == 0) {
        pos_ += 5;
        return Token{TokenType::False, {start, pos_}, {}};
    }
    if (text_.compare(pos_, 4, "null") == 0) {
        pos_ += 4;
        return Token{TokenType::Null, {start, pos_}, {}};
    }
    throw ParseError("unexpected character", pos_);
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    const std::size_t n = text_.size();

    while (true) {
        while (pos_ < n && classes_[pos_] == simd::ByteClass::Whitespace) {
            ++pos_;
        }
        if (pos_ >= n) {
            tokens.push_back(Token{TokenType::EndOfInput, {pos_, pos_}, {}});
            break;
        }

        const std::size_t start = pos_;
        switch (classes_[pos_]) {
            case simd::ByteClass::StructuralOpenBrace:
                tokens.push_back(Token{TokenType::ObjectStart, {start, start + 1}, {}});
                ++pos_;
                break;
            case simd::ByteClass::StructuralCloseBrace:
                tokens.push_back(Token{TokenType::ObjectEnd, {start, start + 1}, {}});
                ++pos_;
                break;
            case simd::ByteClass::StructuralOpenBracket:
                tokens.push_back(Token{TokenType::ArrayStart, {start, start + 1}, {}});
                ++pos_;
                break;
            case simd::ByteClass::StructuralCloseBracket:
                tokens.push_back(Token{TokenType::ArrayEnd, {start, start + 1}, {}});
                ++pos_;
                break;
            case simd::ByteClass::StructuralColon:
                tokens.push_back(Token{TokenType::Colon, {start, start + 1}, {}});
                ++pos_;
                break;
            case simd::ByteClass::StructuralComma:
                tokens.push_back(Token{TokenType::Comma, {start, start + 1}, {}});
                ++pos_;
                break;
            case simd::ByteClass::Quote:
                tokens.push_back(scan_string());
                break;
            default: {
                const char c = text_[pos_];
                if (c == '-' || (c >= '0' && c <= '9')) {
                    tokens.push_back(scan_number());
                } else if (c == 't' || c == 'f' || c == 'n') {
                    tokens.push_back(scan_keyword());
                } else {
                    throw ParseError("unexpected character", pos_);
                }
                break;
            }
        }
    }

    return tokens;
}

namespace {

class Parser {
public:
    explicit Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

    JsonValue parse_document() {
        JsonValue value = parse_value();
        expect(TokenType::EndOfInput, "end of input");
        return value;
    }

private:
    JsonValue parse_value() {
        const Token& token = peek();
        switch (token.type) {
            case TokenType::ObjectStart:
                return parse_object();
            case TokenType::ArrayStart:
                return parse_array();
            case TokenType::String: {
                std::string text = token.text;
                advance();
                return JsonValue(std::move(text));
            }
            case TokenType::Number: {
                const double value = parse_number_text(token.text, token.range.begin);
                advance();
                return JsonValue(value);
            }
            case TokenType::True:
                advance();
                return JsonValue(true);
            case TokenType::False:
                advance();
                return JsonValue(false);
            case TokenType::Null:
                advance();
                return JsonValue(nullptr);
            default:
                throw ParseError("expected a value", token.range.begin);
        }
    }

    JsonValue parse_object() {
        const Token& open = peek();
        if (depth_ >= kMaxNestingDepth) {
            throw ParseError("maximum nesting depth exceeded", open.range.begin);
        }
        ++depth_;
        expect(TokenType::ObjectStart, "'{'");
        JsonObject members;
        if (peek().type == TokenType::ObjectEnd) {
            advance();
            --depth_;
            return JsonValue(std::move(members));
        }
        while (true) {
            const Token& key_token = peek();
            if (key_token.type != TokenType::String) {
                throw ParseError("expected string key", key_token.range.begin);
            }
            std::string key = key_token.text;
            advance();
            expect(TokenType::Colon, "':'");
            members.emplace_back(std::move(key), parse_value());
            if (peek().type == TokenType::Comma) {
                advance();
                continue;
            }
            break;
        }
        expect(TokenType::ObjectEnd, "'}'");
        --depth_;
        return JsonValue(std::move(members));
    }

    JsonValue parse_array() {
        const Token& open = peek();
        if (depth_ >= kMaxNestingDepth) {
            throw ParseError("maximum nesting depth exceeded", open.range.begin);
        }
        ++depth_;
        expect(TokenType::ArrayStart, "'['");
        JsonArray items;
        if (peek().type == TokenType::ArrayEnd) {
            advance();
            --depth_;
            return JsonValue(std::move(items));
        }
        while (true) {
            items.push_back(parse_value());
            if (peek().type == TokenType::Comma) {
                advance();
                continue;
            }
            break;
        }
        expect(TokenType::ArrayEnd, "']'");
        --depth_;
        return JsonValue(std::move(items));
    }

    [[nodiscard]] const Token& peek() const {
        return tokens_[pos_];
    }

    void advance() {
        if (pos_ + 1 < tokens_.size()) {
            ++pos_;
        }
    }

    void expect(TokenType type, const char* what) {
        if (peek().type != type) {
            throw ParseError(std::string("expected ") + what, peek().range.begin);
        }
        advance();
    }

    static double parse_number_text(const std::string& text, std::size_t offset) {
        double value = 0.0;
        const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
        if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) {
            throw ParseError("invalid numeric literal", offset);
        }
        return value;
    }

    // Bounds parse_value/parse_object/parse_array's mutual recursion so a
    // deeply nested document (e.g. thousands of "[") fails with a ParseError
    // instead of exhausting the call stack.
    static constexpr int kMaxNestingDepth = 512;

    std::vector<Token> tokens_;
    std::size_t pos_ = 0;
    int depth_ = 0;
};

} // namespace

JsonValue parse_strict(std::string_view text) {
    Lexer lexer(text);
    Parser parser(lexer.tokenize());
    return parser.parse_document();
}

} // namespace mljsonrepair
