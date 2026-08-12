#include <iostream>
#include <string_view>

#include "mljsonrepair/mljsonrepair.hpp"

int main() {
    using namespace mljsonrepair;

    Repairer repairer = Repairer::builder().build();

    // A grab-bag of the kind of malformed JSON LLMs actually produce:
    // unquoted keys, a single-quoted string, a Python literal, and a
    // missing closing brace.
    const std::string_view malformed = R"({name: 'Ada', "age": 30, "active": True)";

    RepairResult result = repairer.repair(malformed);

    std::cout << "Input:    " << malformed << "\n";
    std::cout << "Repaired: " << result.value.dump() << "\n";
    std::cout << "Applied " << result.repairs.size() << " repair(s):\n";
    for (const RepairNote& note : result.repairs) {
        std::cout << "  - " << note.description << " (offset " << note.offset << ")\n";
    }

    return 0;
}
