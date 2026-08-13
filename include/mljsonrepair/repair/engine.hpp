#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "mljsonrepair/anomaly.hpp"
#include "mljsonrepair/value.hpp"

namespace mljsonrepair {

class CompiledSchema;

// A single repair applied by the RepairEngine's fixed-point loop. `kind` is
// the AnomalyKind of the rule that produced it — most kinds only
// reinterpret/relocate bytes already present in the input (e.g. removing a
// trailing comma, closing an unterminated string), but
// AnomalyKind::MissingValue means the rule invented a value that was not in
// the input at all (see RepairResult::has_fabricated_value).
struct RepairNote {
    std::string description;
    std::size_t offset;
    AnomalyKind kind;
};

struct RepairResult {
    JsonValue value;
    std::vector<RepairNote> repairs;
    bool was_malformed = false;
    // True if any applied repair invented a value not present in the input
    // (MissingValueRule filling a dangling object value), as opposed to
    // repairs that only reformat/relocate bytes the model already produced.
    // A tool-call caller that wants to fast-fail on fabricated fields — even
    // when the schema didn't mark the property "x-no-guess" — should check
    // this before executing repaired output as a real transaction.
    bool has_fabricated_value = false;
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
