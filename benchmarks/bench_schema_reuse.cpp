#include <string_view>

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mljsonrepair/repairer.hpp"

using namespace mljsonrepair;

namespace {

constexpr std::string_view kSchemaText = R"({
    "type": "object",
    "properties": {
        "location": {"type": "string"},
        "unit": {"enum": ["celsius", "fahrenheit"]}
    }
})";

constexpr std::string_view kToolCallOutput = R"({"location": "Paris", "unit":)";

} // namespace

// Quantifies the reason the public API is a builder that compiles a schema
// once rather than a free function taking a schema every call: an agent
// framework calling the same tool's Repairer many times per session should
// not re-pay schema-compilation cost on each call.
TEST_CASE("reused Repairer vs rebuilding one per call", "[benchmark][schema]") {
    const Repairer reused_repairer = Repairer::builder().schema(kSchemaText).build();

    BENCHMARK("reused Repairer (schema compiled once, outside the loop)") {
        return reused_repairer.repair(kToolCallOutput).value.dump();
    };

    BENCHMARK("rebuilt Repairer every call (schema recompiled each time)") {
        Repairer repairer = Repairer::builder().schema(kSchemaText).build();
        return repairer.repair(kToolCallOutput).value.dump();
    };
}
