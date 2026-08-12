#include "backends.hpp"

namespace mljsonrepair::simd::detail {

void classify_chunk_scalar(const char* data, std::size_t length, ByteClass* out) noexcept {
    for (std::size_t i = 0; i < length; ++i) {
        switch (data[i]) {
            case ' ': case '\t': case '\n': case '\r':
                out[i] = ByteClass::Whitespace;
                break;
            case '"':
                out[i] = ByteClass::Quote;
                break;
            case '\\':
                out[i] = ByteClass::Backslash;
                break;
            case '{':
                out[i] = ByteClass::StructuralOpenBrace;
                break;
            case '}':
                out[i] = ByteClass::StructuralCloseBrace;
                break;
            case '[':
                out[i] = ByteClass::StructuralOpenBracket;
                break;
            case ']':
                out[i] = ByteClass::StructuralCloseBracket;
                break;
            case ':':
                out[i] = ByteClass::StructuralColon;
                break;
            case ',':
                out[i] = ByteClass::StructuralComma;
                break;
            default:
                out[i] = ByteClass::Other;
                break;
        }
    }
}

} // namespace mljsonrepair::simd::detail
