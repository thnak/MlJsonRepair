#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include "mljsonrepair/anomaly.hpp"

namespace mljsonrepair {

class CompiledSchema;

// Context a RepairRule inspects when the strict parser has just failed on
// `text`. error_message is ParseError::what() for the failure; rules match
// against it and against the raw text around error_offset. schema is the
// Repairer's compiled schema, or nullptr if none was configured — rules
// that can use it for disambiguation (e.g. MissingValueRule) treat absence
// as "fall back to a generic default", not as an error.
struct RuleContext {
    std::string_view text;
    std::size_t error_offset;
    std::string_view error_message;
    const CompiledSchema* schema = nullptr;
};

// A single repair strategy. Each rule inspects the failure context and
// either proposes exactly one edit expected to resolve it, or declines by
// returning std::nullopt so RepairEngine tries the next rule in its list.
class RepairRule {
public:
    virtual ~RepairRule() = default;

    [[nodiscard]] virtual AnomalyKind kind() const noexcept = 0;
    [[nodiscard]] virtual std::optional<CandidateFix> try_fix(const RuleContext& ctx) const = 0;
};

} // namespace mljsonrepair
