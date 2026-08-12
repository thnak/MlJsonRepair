#include <string>
#include <string_view>
#include <vector>

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mljsonrepair/simd/classify.hpp"

using namespace mljsonrepair::simd;

namespace {

// A repeating JSON-ish pattern so every ByteClass (whitespace, quotes,
// structural chars, plain content) actually gets exercised, not just
// ByteClass::Other.
std::string make_sample(std::size_t size) {
    static constexpr std::string_view unit = R"({"key": "value", "n": 123, "arr": [1,2,3]}, )";
    std::string text;
    text.reserve(size + unit.size());
    while (text.size() < size) {
        text += unit;
    }
    text.resize(size);
    return text;
}

} // namespace

// Measured on this dev machine (Windows, Clang targeting the MSVC ABI):
// AVX2 is a consistent ~2.5-2.9x win over scalar. SSE2, surprisingly, is
// not — it's been ~3-7x *slower* than scalar on every sample tried here,
// including prose-heavy content. That's not a correctness bug (see
// test_simd_classify.cpp's differential test — SSE2's output is verified
// byte-identical to scalar); it's that -O3 already compiles the scalar
// switch into a near-optimal jump table, and SSE2 has no per-lane blend
// instruction (that's SSSE3's pshufb or SSE4.1's pblendvb, both above our
// SSE2 baseline), so its classification falls back to a chain of masked
// compares that doesn't clear the bar the scalar path sets. Numbers will
// vary by platform/compiler — this is exactly why this benchmark exists
// rather than a claim in prose.
TEST_CASE("classify_chunk throughput by backend", "[benchmark][simd]") {
    const std::string sample = make_sample(1 << 20); // 1 MiB
    std::vector<ByteClass> out(sample.size());

    BENCHMARK("scalar") {
        force_backend(Backend::Scalar);
        classify_chunk(sample.data(), sample.size(), out.data());
        return out.back();
    };

    if (backend_available(Backend::SSE2)) {
        BENCHMARK("sse2") {
            force_backend(Backend::SSE2);
            classify_chunk(sample.data(), sample.size(), out.data());
            return out.back();
        };
    }

    if (backend_available(Backend::AVX2)) {
        BENCHMARK("avx2") {
            force_backend(Backend::AVX2);
            classify_chunk(sample.data(), sample.size(), out.data());
            return out.back();
        };
    }

    if (backend_available(Backend::NEON)) {
        BENCHMARK("neon") {
            force_backend(Backend::NEON);
            classify_chunk(sample.data(), sample.size(), out.data());
            return out.back();
        };
    }

    force_backend(Backend::Auto);
}
