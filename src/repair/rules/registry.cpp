#include "mljsonrepair/repair/rules/rules.hpp"

namespace mljsonrepair {

std::vector<std::unique_ptr<RepairRule>> default_rules() {
    std::vector<std::unique_ptr<RepairRule>> rules;
    // Most specific/safe first, so ambiguous character patterns are claimed
    // by the rule that understands them before a more general rule guesses.
    rules.push_back(std::make_unique<UnterminatedStringRule>());
    rules.push_back(std::make_unique<TrailingCommaRule>());
    rules.push_back(std::make_unique<TrailingGarbageRule>());
    rules.push_back(std::make_unique<MarkdownFenceOpenRule>());
    rules.push_back(std::make_unique<CommentRule>());
    rules.push_back(std::make_unique<SingleQuotedStringRule>());
    rules.push_back(std::make_unique<PythonLiteralRule>());
    rules.push_back(std::make_unique<UnquotedKeyRule>());
    // MissingValueRule must run before UnbalancedBracketsRule: both can
    // trigger on the same "ran out of input" offset, but only
    // MissingValueRule notices the dangling ':' and fixes it correctly —
    // UnbalancedBracketsRule would just close the brackets around it,
    // leaving a colon with no value.
    rules.push_back(std::make_unique<MissingValueRule>());
    rules.push_back(std::make_unique<UnbalancedBracketsRule>());
    return rules;
}

} // namespace mljsonrepair
