#pragma once

#include <cstddef>
#include <cstdint>

namespace mljsonrepair::simd {

// Per-byte structural classification produced by classify_chunk(). This is
// the interface SIMD backends (SSE2/AVX2/NEON, runtime-dispatched in
// dispatch.cpp) implement alongside the scalar version — the lexer is
// written against this signature and is unaffected by which backend
// actually runs underneath it.
enum class ByteClass : std::uint8_t {
    Other = 0,
    Whitespace,
    Quote,
    Backslash,
    StructuralOpenBrace,
    StructuralCloseBrace,
    StructuralOpenBracket,
    StructuralCloseBracket,
    StructuralColon,
    StructuralComma,
};

// Classifies `length` bytes starting at `data`, writing one ByteClass per
// byte into `out` (which must have room for `length` entries). Dispatches
// at runtime to the best backend available on the current CPU among those
// compiled into this build (see force_backend() to override).
void classify_chunk(const char* data, std::size_t length, ByteClass* out) noexcept;

// Backend selectable via force_backend(), primarily so tests can run the
// same input through every compiled-in backend and diff the results against
// the scalar reference. Backend::Auto (the default) restores normal
// runtime CPU-feature dispatch.
enum class Backend {
    Auto,
    Scalar,
    SSE2,
    AVX2,
    NEON,
};

// Forces classify_chunk() to use `backend` regardless of CPU features.
// Forcing a backend that either wasn't compiled into this build or isn't
// supported by the current CPU silently falls back to Scalar. Not
// thread-safe against concurrent classify_chunk() calls on other threads;
// intended for single-threaded test scenarios.
void force_backend(Backend backend) noexcept;

// True if `backend` was compiled into this build and (for CPU
// feature-gated backends) is supported by the current CPU. Auto and Scalar
// are always available.
[[nodiscard]] bool backend_available(Backend backend) noexcept;

} // namespace mljsonrepair::simd
