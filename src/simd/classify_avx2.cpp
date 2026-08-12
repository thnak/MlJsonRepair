#include "backends.hpp"

#include <immintrin.h> // AVX2

namespace mljsonrepair::simd::detail {

namespace {

inline __m256i eq(__m256i chunk, char value) {
    return _mm256_cmpeq_epi8(chunk, _mm256_set1_epi8(value));
}

} // namespace

// Unlike SSE2, AVX2 has a per-lane blend (_mm256_blendv_epi8), so the whole
// classification is vectorized end to end: no scalar bit-testing loop. Most
// bytes in real JSON (string/number content) match none of the candidate
// values, so a chunk that's entirely "nothing special" skips the blend
// chain entirely via a single store of zero (ByteClass::Other == 0).
void classify_chunk_avx2(const char* data, std::size_t length, ByteClass* out) noexcept {
    std::size_t i = 0;
    for (; i + 32 <= length; i += 32) {
        const __m256i chunk = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(data + i));

        const __m256i whitespace = _mm256_or_si256(
            _mm256_or_si256(eq(chunk, ' '), eq(chunk, '\t')),
            _mm256_or_si256(eq(chunk, '\n'), eq(chunk, '\r')));
        const __m256i quote = eq(chunk, '"');
        const __m256i backslash = eq(chunk, '\\');
        const __m256i open_brace = eq(chunk, '{');
        const __m256i close_brace = eq(chunk, '}');
        const __m256i open_bracket = eq(chunk, '[');
        const __m256i close_bracket = eq(chunk, ']');
        const __m256i colon = eq(chunk, ':');
        const __m256i comma = eq(chunk, ',');

        const __m256i any_special = _mm256_or_si256(
            _mm256_or_si256(_mm256_or_si256(whitespace, quote), _mm256_or_si256(backslash, open_brace)),
            _mm256_or_si256(_mm256_or_si256(close_brace, open_bracket), _mm256_or_si256(close_bracket,
                _mm256_or_si256(colon, comma))));
        if (_mm256_testz_si256(any_special, any_special)) {
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(out + i), _mm256_setzero_si256());
            continue;
        }

        __m256i result = _mm256_set1_epi8(static_cast<char>(ByteClass::Other));
        result = _mm256_blendv_epi8(result, _mm256_set1_epi8(static_cast<char>(ByteClass::Whitespace)), whitespace);
        result = _mm256_blendv_epi8(result, _mm256_set1_epi8(static_cast<char>(ByteClass::Quote)), quote);
        result = _mm256_blendv_epi8(result, _mm256_set1_epi8(static_cast<char>(ByteClass::Backslash)), backslash);
        result = _mm256_blendv_epi8(
            result, _mm256_set1_epi8(static_cast<char>(ByteClass::StructuralOpenBrace)), open_brace);
        result = _mm256_blendv_epi8(
            result, _mm256_set1_epi8(static_cast<char>(ByteClass::StructuralCloseBrace)), close_brace);
        result = _mm256_blendv_epi8(
            result, _mm256_set1_epi8(static_cast<char>(ByteClass::StructuralOpenBracket)), open_bracket);
        result = _mm256_blendv_epi8(
            result, _mm256_set1_epi8(static_cast<char>(ByteClass::StructuralCloseBracket)), close_bracket);
        result = _mm256_blendv_epi8(result, _mm256_set1_epi8(static_cast<char>(ByteClass::StructuralColon)), colon);
        result = _mm256_blendv_epi8(result, _mm256_set1_epi8(static_cast<char>(ByteClass::StructuralComma)), comma);

        _mm256_storeu_si256(reinterpret_cast<__m256i*>(out + i), result);
    }
    // Avoids the AVX/SSE transition penalty on the CPUs that still have one
    // for code following this function that touches SSE registers.
    _mm256_zeroupper();
    classify_chunk_scalar(data + i, length - i, out + i);
}

} // namespace mljsonrepair::simd::detail
