#include "mljsonrepair/repair/engine.hpp"

#include <algorithm>
#include <unordered_set>

#include "mljsonrepair/lexer.hpp"
#include "mljsonrepair/repair/rules/rules.hpp"
#include "mljsonrepair/schema.hpp"

namespace mljsonrepair {

RepairEngine::RepairEngine(int max_iterations, const CompiledSchema* schema)
    : max_iterations_(max_iterations), schema_(schema) {}

RepairResult RepairEngine::repair(std::string_view text) const {
    const std::vector<std::unique_ptr<RepairRule>> rules = default_rules();

    std::string working(text);
    std::vector<RepairNote> notes;
    std::unordered_set<std::string> seen_states;

    for (int iteration = 0; iteration < max_iterations_; ++iteration) {
        try {
            JsonValue value = parse_strict(working);
            RepairResult result;
            result.value = std::move(value);
            result.repairs = std::move(notes);
            result.was_malformed = !result.repairs.empty();
            result.has_fabricated_value = std::any_of(
                result.repairs.begin(), result.repairs.end(),
                [](const RepairNote& note) { return note.kind == AnomalyKind::MissingValue; });
            return result;
        } catch (const ParseError& error) {
            if (!seen_states.insert(working).second) {
                throw ParseError(
                    std::string("repair loop detected a cycle (a fix reversed an earlier fix): ") +
                        error.what(),
                    error.offset());
            }

            const RuleContext ctx{working, error.offset(), error.what(), schema_};
            std::optional<CandidateFix> fix;
            AnomalyKind fix_kind{}; // only read when fix.has_value(), set on the same iteration
            for (const auto& rule : rules) {
                fix = rule->try_fix(ctx);
                if (fix.has_value()) {
                    fix_kind = rule->kind();
                    break;
                }
            }

            if (!fix.has_value()) {
                throw; // no rule could explain this error; propagate it as-is
            }

            notes.push_back(RepairNote{fix->description, fix->range.begin, fix_kind});
            working = working.substr(0, fix->range.begin) + fix->replacement +
                      working.substr(fix->range.end);
        }
    }

    throw ParseError("repair loop exceeded max_iterations without converging", working.size());
}

} // namespace mljsonrepair
