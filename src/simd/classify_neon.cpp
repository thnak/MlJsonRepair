#include "backends.hpp"

#include <arm_neon.h>

namespace mljsonrepair::simd::detail {

namespace {

inline uint8x16_t eq(uint8x16_t chunk, char value) {
    return vceqq_u8(chunk, vdupq_n_u8(static_cast<std::uint8_t>(value)));
}

} // namespace

// NEON is AAPCS64 baseline on ARM64, so this kernel needs no separate
// runtime feature check (unlike SSE2/AVX2 on x86) — if MLJSONREPAIR_HAS_NEON
// is defined, dispatch.cpp always selects it. vbslq_u8 blends per-lane the
// same way AVX2's blendv does, so classification stays fully vectorized.
void classify_chunk_neon(const char* data, std::size_t length, ByteClass* out) noexcept {
    std::size_t i = 0;
    for (; i + 16 <= length; i += 16) {
        const uint8x16_t chunk = vld1q_u8(reinterpret_cast<const std::uint8_t*>(data + i));

        const uint8x16_t whitespace = vorrq_u8(
            vorrq_u8(eq(chunk, ' '), eq(chunk, '\t')), vorrq_u8(eq(chunk, '\n'), eq(chunk, '\r')));
        const uint8x16_t quote = eq(chunk, '"');
        const uint8x16_t backslash = eq(chunk, '\\');
        const uint8x16_t open_brace = eq(chunk, '{');
        const uint8x16_t close_brace = eq(chunk, '}');
        const uint8x16_t open_bracket = eq(chunk, '[');
        const uint8x16_t close_bracket = eq(chunk, ']');
        const uint8x16_t colon = eq(chunk, ':');
        const uint8x16_t comma = eq(chunk, ',');

        uint8x16_t result = vdupq_n_u8(static_cast<std::uint8_t>(ByteClass::Other));
        result = vbslq_u8(whitespace, vdupq_n_u8(static_cast<std::uint8_t>(ByteClass::Whitespace)), result);
        result = vbslq_u8(quote, vdupq_n_u8(static_cast<std::uint8_t>(ByteClass::Quote)), result);
        result = vbslq_u8(backslash, vdupq_n_u8(static_cast<std::uint8_t>(ByteClass::Backslash)), result);
        result = vbslq_u8(
            open_brace, vdupq_n_u8(static_cast<std::uint8_t>(ByteClass::StructuralOpenBrace)), result);
        result = vbslq_u8(
            close_brace, vdupq_n_u8(static_cast<std::uint8_t>(ByteClass::StructuralCloseBrace)), result);
        result = vbslq_u8(
            open_bracket, vdupq_n_u8(static_cast<std::uint8_t>(ByteClass::StructuralOpenBracket)), result);
        result = vbslq_u8(
            close_bracket, vdupq_n_u8(static_cast<std::uint8_t>(ByteClass::StructuralCloseBracket)), result);
        result = vbslq_u8(colon, vdupq_n_u8(static_cast<std::uint8_t>(ByteClass::StructuralColon)), result);
        result = vbslq_u8(comma, vdupq_n_u8(static_cast<std::uint8_t>(ByteClass::StructuralComma)), result);

        vst1q_u8(reinterpret_cast<std::uint8_t*>(out + i), result);
    }
    classify_chunk_scalar(data + i, length - i, out + i);
}

} // namespace mljsonrepair::simd::detail
