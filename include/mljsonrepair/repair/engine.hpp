#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "mljsonrepair/value.hpp"

namespace mljsonrepair {

class CompiledSchema;

// A single repair applied by the RepairEngine's fixed-point loop.
struct RepairNote {
    std::string description;
    std::size_t offset;
};

struct RepairResult {
    JsonValue value;
    std::vector<RepairNote> repairs;
    bool was_malformed = false;
};

// The repair layer loop: attempts a strict parse, and on failure asks each
// registered RepairRule (see repair/rules/rules.hpp) in priority order to
// propose a fix for the reported error, applies it, and re-parses from
// scratch. Because each pass fixes exactly the one error parse_strict just
// reported and then fully re-lexes, there is no stale-offset problem to
// solve — the "apply an edit script back-to-front" concern only arises when
// multiple edits land in the same pass, which this design avoids entirely.
//
// Terminates when: a parse succeeds; no rule can explain the current error
// (rethrown as-is); the working buffer returns to a state already seen this
// session (cycle/thrash guard — one rule undid another's fix); or
// max_iterations is reached, whichever comes first.
class RepairEngine {
public:
    // `schema`, if non-null, must outlive this RepairEngine. Passed through
    // to each rule via RuleContext for schema-guided disambiguation (e.g.
    // MissingValueRule filling a dangling object value with a
    // type-appropriate default instead of null).
    explicit RepairEngine(int max_iterations, const CompiledSchema* schema = nullptr);

    [[nodiscard]] RepairResult repair(std::string_view text) const;

private:
    int max_iterations_;
    const CompiledSchema* schema_;
};

} // namespace mljsonrepair
