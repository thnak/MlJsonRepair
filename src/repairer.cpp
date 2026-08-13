#include "mljsonrepair/repairer.hpp"

#include <optional>

#include "mljsonrepair/lexer.hpp"
#include "mljsonrepair/schema.hpp"

namespace mljsonrepair {

struct Repairer::Impl {
    int max_iterations = 8;
    bool strict = false;
    // Compiled exactly once, in RepairerBuilder::build() — this is what
    // makes a Repairer cheap to reuse across many repair() calls instead of
    // recompiling the schema on every call.
    std::optional<CompiledSchema> schema;
};

namespace {

RepairResult run_repair(std::string_view text, const Repairer::Impl& impl) {
    if (impl.strict) {
        // No repair loop at all: parse_strict() either succeeds outright
        // (nothing to report — an already-valid document isn't "repaired")
        // or throws ParseError, which propagates to the caller unchanged.
        // This is what makes strict() a hard fail-closed switch rather than
        // a softer "repair but flag it" policy.
        RepairResult result;
        result.value = parse_strict(text);
        return result;
    }
    const CompiledSchema* schema = impl.schema.has_value() ? &(*impl.schema) : nullptr;
    RepairEngine engine(impl.max_iterations, schema);
    return engine.repair(text);
}

} // namespace

RepairerBuilder& RepairerBuilder::schema(std::string_view json_schema_text) {
    schema_text_ = std::string(json_schema_text);
    has_schema_ = true;
    return *this;
}

RepairerBuilder& RepairerBuilder::max_iterations(int value) {
    max_iterations_ = value;
    return *this;
}

RepairerBuilder& RepairerBuilder::strict(bool value) {
    strict_ = value;
    return *this;
}

Repairer RepairerBuilder::build() const {
    auto impl = std::make_shared<Repairer::Impl>();
    impl->max_iterations = max_iterations_;
    impl->strict = strict_;
    if (has_schema_) {
        // Parsed/compiled here, once, regardless of how many times the
        // resulting Repairer's repair() is later called — a malformed
        // schema fails fast at build() rather than on the first repair().
        impl->schema = CompiledSchema::parse(schema_text_);
    }
    return Repairer(std::move(impl));
}

Repairer::Repairer(std::shared_ptr<const Impl> impl) : impl_(std::move(impl)) {}

RepairerBuilder Repairer::builder() {
    return RepairerBuilder{};
}

RepairResult Repairer::repair(std::string_view text) const {
    return run_repair(text, *impl_);
}

StreamingRepairer Repairer::open_stream() const {
    return StreamingRepairer(impl_);
}

StreamingRepairer::StreamingRepairer(std::shared_ptr<const Repairer::Impl> impl)
    : impl_(std::move(impl)) {}

FeedStatus StreamingRepairer::feed(std::string_view chunk) {
    buffer_.append(chunk);
    // A plain strict-parse status check, never RepairEngine — truncation
    // repairs must not fire just because a string or bracket happens to be
    // open when a chunk boundary lands. Re-parses the whole buffer on every
    // call, trading O(n^2) total cost for many small chunks against the
    // simplicity of not maintaining incremental lexer state; acceptable for
    // the LLM-response-sized payloads this library targets.
    try {
        (void)parse_strict(buffer_.view());
        return FeedStatus::WellFormed;
    } catch (const ParseError&) {
        return FeedStatus::Pending;
    }
}

RepairResult StreamingRepairer::finish() {
    return run_repair(buffer_.view(), *impl_);
}

} // namespace mljsonrepair
