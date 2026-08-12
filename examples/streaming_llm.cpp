#include <iostream>
#include <string_view>
#include <vector>

#include "mljsonrepair/mljsonrepair.hpp"

int main() {
    using namespace mljsonrepair;

    Repairer repairer = Repairer::builder().build();
    StreamingRepairer session = repairer.open_stream();

    // Simulates an LLM streaming its response in chunks; the connection
    // happens to close before a final closing brace ever arrives.
    const std::vector<std::string_view> chunks = {
        R"({"tool": "search", )",
        R"("query": "weather in )",
        R"(Paris", "limit": 5)",
    };

    for (std::string_view chunk : chunks) {
        const FeedStatus status = session.feed(chunk);
        std::cout << "fed " << chunk.size() << " bytes -> "
                  << (status == FeedStatus::WellFormed ? "well-formed so far" : "pending") << "\n";
    }

    // No more chunks are coming and there was no clean end-of-stream
    // signal — the caller (not the library) decides that and calls
    // finish() itself, which is the only place truncation-style repairs
    // (like closing that dangling brace) are allowed to run.
    RepairResult result = session.finish();
    std::cout << "Repaired: " << result.value.dump() << "\n";

    return 0;
}
