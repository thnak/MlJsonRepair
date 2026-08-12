#include <chrono>
#include <iostream>
#include <string_view>
#include <vector>

#include "mljsonrepair/mljsonrepair.hpp"

// Demonstrates the use case that shaped the fluent builder API: an agent
// framework registers one Repairer per tool, bound to that tool's
// parameter schema, once at startup — then reuses it on every invocation
// of that tool for the rest of the session, paying schema-compilation cost
// exactly once rather than on every call.
int main() {
    using namespace mljsonrepair;
    using clock = std::chrono::steady_clock;

    const auto build_start = clock::now();
    Repairer weather_tool_repairer = Repairer::builder()
                                          .schema(R"({
                                              "type": "object",
                                              "properties": {
                                                  "location": {"type": "string"},
                                                  "unit": {"enum": ["celsius", "fahrenheit"]}
                                              }
                                          })")
                                          .build();
    const auto build_elapsed = clock::now() - build_start;

    // Simulates many tool-call responses from an LLM across an agent
    // session, each malformed the way real model output tends to be: a
    // trailing comma, a dangling field, single quotes, a missing brace.
    const std::vector<std::string_view> tool_call_outputs = {
        R"({"location": "Paris", "unit": "celsius",})",
        R"({"location": "Tokyo", "unit":)",
        R"({'location': 'Berlin', 'unit': 'fahrenheit'})",
        R"({"location": "Cairo")",
    };

    const auto calls_start = clock::now();
    for (std::string_view output : tool_call_outputs) {
        const RepairResult result = weather_tool_repairer.repair(output);
        std::cout << result.value.dump() << "\n";
    }
    const auto calls_elapsed = clock::now() - calls_start;

    const auto to_us = [](auto duration) {
        return std::chrono::duration_cast<std::chrono::microseconds>(duration).count();
    };
    std::cout << "\nschema compiled once at build(): " << to_us(build_elapsed) << " us\n";
    std::cout << tool_call_outputs.size() << " repair() calls reusing it: " << to_us(calls_elapsed)
              << " us total\n";

    return 0;
}
