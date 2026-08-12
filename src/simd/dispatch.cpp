#include "mljsonrepair/simd/classify.hpp"

#include <atomic>

#include "backends.hpp"

#if defined(MLJSONREPAIR_HAS_X86_SIMD) && defined(_MSC_VER)
#include <immintrin.h>
#include <intrin.h>
#endif

namespace mljsonrepair::simd {

namespace {

enum class SelectedBackend {
    Scalar,
    SSE2,
    AVX2,
    NEON,
};

#if defined(MLJSONREPAIR_HAS_X86_SIMD)

bool cpu_supports_sse2() noexcept {
#if defined(_MSC_VER)
    int info[4] = {0, 0, 0, 0};
    __cpuid(info, 1);
    return (info[3] & (1 << 26)) != 0; // SSE2 bit in EDX
#else
    __builtin_cpu_init();
    return __builtin_cpu_supports("sse2");
#endif
}

bool cpu_supports_avx2() noexcept {
#if defined(_MSC_VER)
    int leaf1[4] = {0, 0, 0, 0};
    __cpuid(leaf1, 1);
    const bool osxsave = (leaf1[2] & (1 << 27)) != 0;
    const bool avx = (leaf1[2] & (1 << 28)) != 0;
    if (!osxsave || !avx) {
        return false;
    }
    // CPUID can report AVX support while the OS hasn't enabled AVX/YMM
    // state saving; confirm via XGETBV before trusting it.
    const unsigned long long xcr0 = _xgetbv(0);
    if ((xcr0 & 0x6) != 0x6) {
        return false;
    }
    int leaf7[4] = {0, 0, 0, 0};
    __cpuidex(leaf7, 7, 0);
    return (leaf7[1] & (1 << 5)) != 0; // AVX2 bit in EBX
#else
    __builtin_cpu_init();
    return __builtin_cpu_supports("avx2");
#endif
}

#endif // MLJSONREPAIR_HAS_X86_SIMD

SelectedBackend detect_backend() noexcept {
#if defined(MLJSONREPAIR_HAS_X86_SIMD)
    if (cpu_supports_avx2()) {
        return SelectedBackend::AVX2;
    }
    if (cpu_supports_sse2()) {
        return SelectedBackend::SSE2;
    }
    return SelectedBackend::Scalar;
#elif defined(MLJSONREPAIR_HAS_NEON)
    return SelectedBackend::NEON;
#else
    return SelectedBackend::Scalar;
#endif
}

// -1 = auto (use detect_backend()); otherwise a SelectedBackend value, set
// only by the force_backend() test hook.
std::atomic<int> g_forced_backend{-1};

SelectedBackend current_backend() noexcept {
    const int forced = g_forced_backend.load(std::memory_order_relaxed);
    if (forced >= 0) {
        return static_cast<SelectedBackend>(forced);
    }
    // Thread-safe, computed once: Repairer is documented as shareable
    // across threads, and this is the one piece of mutable global state
    // classify_chunk() depends on in the default (non-forced) path.
    static const SelectedBackend detected = detect_backend();
    return detected;
}

} // namespace

void classify_chunk(const char* data, std::size_t length, ByteClass* out) noexcept {
    const SelectedBackend backend = current_backend();

#if defined(MLJSONREPAIR_HAS_X86_SIMD)
    if (backend == SelectedBackend::AVX2) {
        detail::classify_chunk_avx2(data, length, out);
        return;
    }
    if (backend == SelectedBackend::SSE2) {
        detail::classify_chunk_sse2(data, length, out);
        return;
    }
#endif
#if defined(MLJSONREPAIR_HAS_NEON)
    if (backend == SelectedBackend::NEON) {
        detail::classify_chunk_neon(data, length, out);
        return;
    }
#endif
    (void)backend;
    detail::classify_chunk_scalar(data, length, out);
}

void force_backend(Backend backend) noexcept {
    switch (backend) {
        case Backend::Auto:
            g_forced_backend.store(-1, std::memory_order_relaxed);
            break;
        case Backend::Scalar:
            g_forced_backend.store(static_cast<int>(SelectedBackend::Scalar), std::memory_order_relaxed);
            break;
        case Backend::SSE2:
            g_forced_backend.store(static_cast<int>(SelectedBackend::SSE2), std::memory_order_relaxed);
            break;
        case Backend::AVX2:
            g_forced_backend.store(static_cast<int>(SelectedBackend::AVX2), std::memory_order_relaxed);
            break;
        case Backend::NEON:
            g_forced_backend.store(static_cast<int>(SelectedBackend::NEON), std::memory_order_relaxed);
            break;
    }
}

bool backend_available(Backend backend) noexcept {
    switch (backend) {
        case Backend::Auto:
        case Backend::Scalar:
            return true;
        case Backend::SSE2:
#if defined(MLJSONREPAIR_HAS_X86_SIMD)
            return cpu_supports_sse2();
#else
            return false;
#endif
        case Backend::AVX2:
#if defined(MLJSONREPAIR_HAS_X86_SIMD)
            return cpu_supports_avx2();
#else
            return false;
#endif
        case Backend::NEON:
#if defined(MLJSONREPAIR_HAS_NEON)
            return true;
#else
            return false;
#endif
    }
    return false;
}

} // namespace mljsonrepair::simd
