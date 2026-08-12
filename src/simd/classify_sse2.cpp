#include "backends.hpp"

#include <cstdint>
#include <cstring>
#include <emmintrin.h> // SSE2

namespace mljsonrepair::simd::detail {

namespace {

static_assert(static_cast<int>(ByteClass::Other) == 0,
              "the memset fast path below assumes ByteClass::Other is the zero value");

inline std::uint16_t mask_eq(__m128i chunk, char value) {
    const __m128i needle = _mm_set1_epi8(value);
    const __m128i eq = _mm_cmpeq_epi8(chunk, needle);
    return static_cast<std::uint16_t>(_mm_movemask_epi8(eq));
}

} // namespace

// SSE2 has no per-lane blend instruction (that's SSE4.1's pblendvb), so
// classification is: compute an equality bitmask per candidate byte value
// with vector compares, then assign ByteClass per lane from those masks.
//
// Most bytes in real JSON (string/number content) match none of the
// candidate values, so two things matter more than the compares
// themselves: skip the whole 16-lane loop with a single memset when an
// entire chunk is "nothing special" (ByteClass::Other == 0), and when a
// chunk does contain something special, let each "not special" lane bail
// out after one bit test instead of working through all nine checks to
// fall through to the default. An earlier version always ran the full
// nine-check chain per lane and benchmarked slower than the plain scalar
// switch on typical content — this is the fix for that.
void classify_chunk_sse2(const char* data, std::size_t length, ByteClass* out) noexcept {
    std::size_t i = 0;
    for (; i + 16 <= length; i += 16) {
        const __m128i chunk = _mm_loadu_si128(reinterpret_cast<const __m128i*>(data + i));

        const std::uint16_t whitespace = static_cast<std::uint16_t>(
            mask_eq(chunk, ' ') | mask_eq(chunk, '\t') | mask_eq(chunk, '\n') | mask_eq(chunk, '\r'));
        const std::uint16_t quote = mask_eq(chunk, '"');
        const std::uint16_t backslash = mask_eq(chunk, '\\');
        const std::uint16_t open_brace = mask_eq(chunk, '{');
        const std::uint16_t close_brace = mask_eq(chunk, '}');
        const std::uint16_t open_bracket = mask_eq(chunk, '[');
        const std::uint16_t close_bracket = mask_eq(chunk, ']');
        const std::uint16_t colon = mask_eq(chunk, ':');
        const std::uint16_t comma = mask_eq(chunk, ',');

        const std::uint16_t any_special = static_cast<std::uint16_t>(
            whitespace | quote | backslash | open_brace | close_brace | open_bracket | close_bracket | colon |
            comma);

        if (any_special == 0) {
            std::memset(out + i, 0, 16);
            continue;
        }

        for (std::size_t lane = 0; lane < 16; ++lane) {
            const std::uint16_t bit = static_cast<std::uint16_t>(1u << lane);
            if (!(any_special & bit)) {
                out[i + lane] = ByteClass::Other;
                continue;
            }
            ByteClass cls = ByteClass::Other;
            if (whitespace & bit) cls = ByteClass::Whitespace;
            else if (quote & bit) cls = ByteClass::Quote;
            else if (backslash & bit) cls = ByteClass::Backslash;
            else if (open_brace & bit) cls = ByteClass::StructuralOpenBrace;
            else if (close_brace & bit) cls = ByteClass::StructuralCloseBrace;
            else if (open_bracket & bit) cls = ByteClass::StructuralOpenBracket;
            else if (close_bracket & bit) cls = ByteClass::StructuralCloseBracket;
            else if (colon & bit) cls = ByteClass::StructuralColon;
            else if (comma & bit) cls = ByteClass::StructuralComma;
            out[i + lane] = cls;
        }
    }
    classify_chunk_scalar(data + i, length - i, out + i);
}

} // namespace mljsonrepair::simd::detail
