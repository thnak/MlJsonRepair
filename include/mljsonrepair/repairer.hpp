#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "mljsonrepair/buffer.hpp"
#include "mljsonrepair/repair/engine.hpp"

namespace mljsonrepair {

class Repairer;

// Fluent builder: configure once, call build() to compile the (optional)
// schema and produce an immutable, cheaply-copyable Repairer. Intended to be
// built once (e.g. at agent/tool registration time) and reused across many
// repair() calls, so schema-compilation cost is paid exactly once. build()
// throws if the schema text is malformed, failing fast at setup time rather
// than on the first repair() call.
class RepairerBuilder {
public:
    RepairerBuilder& schema(std::string_view json_schema_text);
    RepairerBuilder& max_iterations(int value);

    // When true, repair() and StreamingRepairer::finish() never run the
    // repair loop at all — they behave exactly like a plain parse_strict()
    // call, throwing ParseError on any malformed input instead of
    // attempting a fix. This is the per-tool "safe to auto-repair or not"
    // switch: build one Repairer per tool/schema and set strict(true) for
    // tools where a fabricated or reinterpreted field is unacceptable (a
    // fast, hard fail-closed policy), and leave it false (the default) for
    // tools where auto-repair is an acceptable trade for availability. For
    // a middle ground — allow repair in general but never invent a specific
    // field's value — mark that field "x-no-guess" in the schema instead
    // (see docs/SUPPORTED_REPAIRS.md), or inspect
    // RepairResult::has_fabricated_value after a non-strict repair.
    RepairerBuilder& strict(bool value);

    [[nodiscard]] Repairer build() const;

private:
    std::string schema_text_;
    bool has_schema_ = false;
    int max_iterations_ = 8;
    bool strict_ = false;
};

class StreamingRepairer;

// Immutable, cheaply-copyable (shared_ptr-backed) repair engine bound to a
// compiled schema and configuration. Safe to reuse across many repair()
// calls and to share across threads.
//
// repair() runs the RepairEngine's iterative repair loop, using the
// compiled schema (if any) to disambiguate fixes, and throws ParseError
// only if the input can't be repaired within max_iterations.
class Repairer {
public:
    [[nodiscard]] static RepairerBuilder builder();

    [[nodiscard]] RepairResult repair(std::string_view text) const;
    [[nodiscard]] StreamingRepairer open_stream() const;

    struct Impl;

private:
    friend class RepairerBuilder;

    explicit Repairer(std::shared_ptr<const Impl> impl);

    std::shared_ptr<const Impl> impl_;
};

// Whether the bytes fed to a StreamingRepairer so far already form a
// complete, valid JSON document on their own — checked with a plain strict
// parse, no repair attempted. WellFormed does not mean "stop feeding"; a
// caller who knows more data is coming should keep calling feed(). Pending
// covers both "incomplete, more data would resolve it" and "malformed" —
// feed() deliberately doesn't try to tell those apart, since only the
// caller's transport knows whether more data is actually coming.
enum class FeedStatus {
    WellFormed,
    Pending,
};

// A single streaming repair session bound to a Repairer's compiled schema.
// Truncation-style repairs (auto-closing strings/brackets, filling a
// dangling value, etc.) only ever run inside finish() — feed() never
// invokes the RepairEngine, only a non-mutating strict-parse status check,
// so an in-progress string or object can never be "fixed" out from under
// data that just hasn't arrived yet. Deciding when no more data is coming
// (an explicit end-of-stream signal, an idle timeout, a closed connection)
// is the caller's job, not something this class infers.
class StreamingRepairer {
public:
    [[nodiscard]] FeedStatus feed(std::string_view chunk);
    [[nodiscard]] RepairResult finish();

private:
    friend class Repairer;

    explicit StreamingRepairer(std::shared_ptr<const Repairer::Impl> impl);

    std::shared_ptr<const Repairer::Impl> impl_;
    StreamBuffer buffer_;
};

} // namespace mljsonrepair
