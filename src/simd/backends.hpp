#pragma once

// Private declarations for the per-ISA classification kernels. Not part of
// the public API (mljsonrepair/simd/classify.hpp exposes only the
// dispatched classify_chunk()); dispatch.cpp selects among these.

#include "mljsonrepair/simd/classify.hpp"

namespace mljsonrepair::simd::detail {

void classify_chunk_scalar(const char* data, std::size_t length, ByteClass* out) noexcept;

#if defined(MLJSONREPAIR_HAS_X86_SIMD)
void classify_chunk_sse2(const char* data, std::size_t length, ByteClass* out) noexcept;
void classify_chunk_avx2(const char* data, std::size_t length, ByteClass* out) noexcept;
#endif

#if defined(MLJSONREPAIR_HAS_NEON)
void classify_chunk_neon(const char* data, std::size_t length, ByteClass* out) noexcept;
#endif

} // namespace mljsonrepair::simd::detail
