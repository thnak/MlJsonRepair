#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "mljsonrepair/simd/classify.hpp"

using namespace mljsonrepair::simd;

namespace {

std::vector<ByteClass> classify_with(Backend backend, std::string_view text) {
    force_backend(backend);
    std::vector<ByteClass> out(text.size());
    if (!text.empty()) {
        classify_chunk(text.data(), text.size(), out.data());
    }
    return out;
}

// Ensures force_backend(Auto) runs even if a REQUIRE above throws, so one
// failing case doesn't leave later tests silently pinned to a forced
// backend.
struct RestoreAutoBackend {
    ~RestoreAutoBackend() { force_backend(Backend::Auto); }
};

} // namespace

TEST_CASE("classify_chunk agrees with the scalar backend across every compiled-in SIMD backend", "[simd]") {
    RestoreAutoBackend restore_guard;

    const std::vector<std::string> samples = {
        "",
        "{",
        "   \t\n\r  ",
        R"({"a":1,"b":[true,false,null],"c":"esc\"aped\\str"})",
        std::string(200, 'x'),
        R"({"nested":{"deep":{"deeper":[1,2,3,4,5,6,7,8,9,10]}}})",
        // Exercise the scalar tail path across the 16-byte (SSE2/NEON) and
        // 32-byte (AVX2) chunk-size boundaries.
        std::string(15, 'a') + "{",
        std::string(16, 'a') + "{",
        std::string(31, 'a') + "[",
        std::string(32, 'a') + "[",
        std::string(33, 'a') + ",",
    };

    for (const std::string& sample : samples) {
        const std::vector<ByteClass> reference = classify_with(Backend::Scalar, sample);

        if (backend_available(Backend::SSE2)) {
            CAPTURE(sample);
            REQUIRE(classify_with(Backend::SSE2, sample) == reference);
        }
        if (backend_available(Backend::AVX2)) {
            CAPTURE(sample);
            REQUIRE(classify_with(Backend::AVX2, sample) == reference);
        }
        if (backend_available(Backend::NEON)) {
            CAPTURE(sample);
            REQUIRE(classify_with(Backend::NEON, sample) == reference);
        }
    }
}

TEST_CASE("classify_chunk classifies every structural byte correctly", "[simd]") {
    RestoreAutoBackend restore_guard;
    force_backend(Backend::Scalar);

    const std::string text = " \t\n\r\"\\{}[]:,x";
    std::vector<ByteClass> out(text.size());
    classify_chunk(text.data(), text.size(), out.data());

    REQUIRE(out[0] == ByteClass::Whitespace);
    REQUIRE(out[1] == ByteClass::Whitespace);
    REQUIRE(out[2] == ByteClass::Whitespace);
    REQUIRE(out[3] == ByteClass::Whitespace);
    REQUIRE(out[4] == ByteClass::Quote);
    REQUIRE(out[5] == ByteClass::Backslash);
    REQUIRE(out[6] == ByteClass::StructuralOpenBrace);
    REQUIRE(out[7] == ByteClass::StructuralCloseBrace);
    REQUIRE(out[8] == ByteClass::StructuralOpenBracket);
    REQUIRE(out[9] == ByteClass::StructuralCloseBracket);
    REQUIRE(out[10] == ByteClass::StructuralColon);
    REQUIRE(out[11] == ByteClass::StructuralComma);
    REQUIRE(out[12] == ByteClass::Other);
}

TEST_CASE("force_backend(Auto) restores normal CPU-feature dispatch", "[simd]") {
    RestoreAutoBackend restore_guard;

    force_backend(Backend::AVX2);
    force_backend(Backend::Auto);

    const std::string text = "{}";
    std::vector<ByteClass> out(text.size());
    classify_chunk(text.data(), text.size(), out.data());

    REQUIRE(out[0] == ByteClass::StructuralOpenBrace);
    REQUIRE(out[1] == ByteClass::StructuralCloseBrace);
}

TEST_CASE("Auto and Scalar are always reported available", "[simd]") {
    REQUIRE(backend_available(Backend::Auto));
    REQUIRE(backend_available(Backend::Scalar));
}
