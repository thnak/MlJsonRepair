# Architecture

This document explains how MlJsonRepair is put together and why, for anyone
extending the library (a new repair rule, a new SIMD backend, more of the
JSON Schema spec) rather than just using it.

## Data flow

```
StreamBuffer (raw bytes)
      │
      ▼
simd::classify_chunk()   — per-byte structural classification, SIMD-dispatched
      │
      ▼
Lexer::tokenize()        — token stream; throws ParseError with a byte offset
      │                     on the first malformed token
      ▼
Parser (in lexer.cpp)    — recursive descent, builds JsonValue or rethrows
      │                     the ParseError with its offset intact
      ▼
RepairEngine::repair()   — catches ParseError, asks each RepairRule in turn
      │                     to explain it, applies the first fix that
      │                     matches, re-parses from scratch, repeats
      ▼
RepairResult             — { JsonValue value; vector<RepairNote> repairs;
                              bool was_malformed; }
```

`Repairer` and `StreamingRepairer` (`repairer.hpp`) are the public façade over
`RepairEngine`; `RepairerBuilder` compiles an optional `CompiledSchema`
exactly once and hands both the schema pointer and `max_iterations` to
`RepairEngine`'s constructor.

## The repair loop

`RepairEngine::repair()` (`src/repair/engine.cpp`) is a plain loop, not the
generic "collect all anomalies, apply an edit script" machinery you might
expect from a document like this. That's deliberate: `parse_strict()` (the
strict lexer/parser) reports exactly one error location per attempt, so each
pass has exactly one anomaly to fix. The loop is:

1. Try `parse_strict(working)`. Success → done, return the value plus every
   `RepairNote` collected so far.
2. On `ParseError`, build a `RuleContext { text, error_offset, error_message,
   schema }` and ask each rule in `default_rules()`'s priority order for a
   `CandidateFix` via `try_fix()`. First match wins.
3. No rule matched → rethrow the original `ParseError` unchanged. The caller
   sees exactly what the strict parser saw.
4. A rule matched → splice its fix into `working` (`substr` + replacement +
   `substr`, not an in-place mutation) and loop back to step 1, i.e. **fully
   re-lex from scratch**.

Because only one edit ever lands per pass, there's no "apply an edit script
back-to-front to avoid stale offsets" problem to solve — the buffer is
never mutated out from under a set of offsets computed against an older
version of itself. Re-lexing the whole (small, LLM-response-sized) buffer
every pass is simpler than incremental re-lexing and was chosen for that
reason, not for performance.

### Termination

Two independent guards, both in `RepairEngine::repair()`:

- **`max_iterations`** (configurable via `RepairerBuilder::max_iterations()`,
  default 8): a hard cap.
- **Cycle detection**: every `working` buffer value seen this session is
  recorded in an `unordered_set<string>`. If a fix ever produces a buffer
  state already seen, that's proof no progress is being made (two rules
  fighting each other, or a rule oscillating) — this throws immediately with
  a "detected a cycle" message rather than spinning until `max_iterations`.

## Rule priority

`default_rules()` (`src/repair/rules/registry.cpp`) returns rules in a fixed
order; the first one whose `try_fix()` doesn't return `nullopt` wins. Order
matters where two rules could plausibly both match the same `error_offset`:

1. `UnterminatedStringRule` — keys off the exact message `"unterminated
   string"`, which by construction only fires when a string ran to literal
   end-of-input.
2. `TrailingCommaRule`
3. `TrailingGarbageRule` — doesn't pattern-match a message at all; it
   speculatively re-parses `text.substr(0, error_offset)` and fires only if
   *that* parses cleanly on its own. (An earlier version matched on the
   parser's `"expected end of input"` message, but trailing prose containing
   e.g. an apostrophe fails at the *lexer* stage instead, as `"unexpected
   character"` — the re-parse check is the general form of both cases.)
4. `MarkdownFenceOpenRule`
5. `CommentRule`
6. `SingleQuotedStringRule`
7. `PythonLiteralRule`
8. `UnquotedKeyRule`
9. `MissingValueRule` — schema-guided (see below). Must run before #10:
   both can trigger on the same "ran out of input" `error_offset`, but only
   this rule notices a dangling `:` and fills the missing value; #10 would
   just close brackets around it and leave the colon still invalid.
10. `UnbalancedBracketsRule` — the general fallback: scans the whole buffer
    with a bracket-matching stack (skipping string contents) and appends
    whatever closers are missing, all in one fix regardless of nesting depth.

A change worth remembering: fixing an array's dangling trailing comma at
end-of-input (`[1,2,`) isn't handled by a dedicated rule. `UnbalancedBracketsRule`
closes it to `[1,2,]` first, then `TrailingCommaRule` cleans up the resulting
`,]` on the *next* pass. Two ordinary passes compose into the right answer
without any rule needing to know about the other.

## SIMD dispatch

`simd::classify_chunk()` (declared in `include/mljsonrepair/simd/classify.hpp`)
is a small state machine over which per-ISA kernel actually runs:

- Kernels live in `src/simd/classify_{scalar,sse2,avx2,neon}.cpp`, each
  implementing `mljsonrepair::simd::detail::classify_chunk_<isa>()`
  (declared in the private header `src/simd/backends.hpp`, not installed).
- `src/simd/dispatch.cpp` picks one at runtime: `__builtin_cpu_supports`
  on GCC/Clang, `__cpuid`/`__cpuidex` + `_xgetbv` (to confirm the *OS* has
  enabled AVX state saving, not just that the CPU reports it) on MSVC. The
  choice is cached in a function-local `static` (thread-safe init, computed
  once).
- `force_backend(Backend)` overrides the cached choice for testing;
  `backend_available(Backend)` reports whether a given backend was both
  compiled in and is usable on the current CPU. `tests/test_simd_classify.cpp`
  runs the same input through every compiled-in backend and diffs the
  output against the scalar reference — this is the test that actually
  proves the SIMD kernels are correct, not just fast.
- Per-ISA object libraries in `src/CMakeLists.txt` exist because MSVC has no
  per-function `target("avx2")` attribute the way GCC/Clang do — `/arch:AVX2`
  only applies at translation-unit granularity, so each ISA needs its own
  `.cpp` file compiled as its own CMake `OBJECT` library with its own flags.
  An architecture the build isn't targeting (e.g. NEON object files on an
  x86 build) is excluded from the build graph entirely via
  `cmake/DetectArch.cmake`, rather than compiled and `#ifdef`-guarded.

SSE2 classifies via `_mm_cmpeq_epi8` + `_mm_movemask_epi8` into 16-bit masks
(SSE2 alone has no per-lane blend instruction — that's SSE4.1's `pblendvb`,
above this kernel's baseline), then assigns `ByteClass` per lane from those
masks: a whole chunk that's "nothing special" (the common case — most JSON
content is ordinary string/number bytes) is a single `memset` (`ByteClass::Other`
is the zero value), and a chunk that does contain something special still
lets each *unmatched* lane bail out after one bit test rather than working
through the full match chain. AVX2 and NEON classify fully in vector form via
`_mm256_blendv_epi8` / `vbslq_u8` respectively (also with the same
all-Other-chunk fast path for AVX2, via `_mm256_testz_si256`), with no
per-lane branching at all.

**Benchmark this, don't assume it.** `benchmarks/bench_classify.cpp` measures
these against the scalar reference, and the results are worth reading before
trusting a "SIMD is faster" instinct: on the machine this was built on
(Windows, Clang targeting the MSVC ABI), AVX2 is a consistent ~2.5-2.9x win,
but SSE2 measured *slower* than scalar — by 3-7x, on both punctuation-dense
and prose-heavy samples — even after the fast-path optimization above. This
isn't a correctness issue (the differential test above still holds), it's
that `-O3` already compiles the scalar `switch` into a near-optimal jump
table, and beating that with hand-written SIMD needs a `pshufb`-based
lookup-table classifier (SSSE3+, above the SSE2 baseline this kernel
targets) — a masked-compare chain alone doesn't clear the bar. SSE2 stays in
the dispatch ladder as a correct, tested fallback for pre-AVX2 x86-64 CPUs;
its performance characteristics are simply more nuanced than "SIMD wins,"
and this doc would rather say that plainly than repeat an unverified claim.

## Schema subset and disambiguation

`CompiledSchema` (`schema.hpp`/`schema.cpp`) parses a JSON Schema *subset* —
`type`, `required`, `properties`, `items`, `enum`, `default` — plus one
vendor extension, `x-no-guess`, into an immutable tree of
`shared_ptr<const CompiledSchema>` nodes. `$ref`, `allOf`, `anyOf`, `oneOf`,
and `not` are explicitly rejected with `SchemaError` rather than silently
ignored, so a schema author never has a false sense that an unsupported
constraint is being enforced.

`RepairerBuilder::build()` calls `CompiledSchema::parse()` exactly once — this
is what makes a `Repairer` cheap to build once (e.g. at agent/tool
registration time) and reuse across every subsequent `repair()` call without
re-paying parse cost.

Right now exactly one rule consults the schema: `MissingValueRule`
(`src/repair/rules/schema_rules.cpp`). It fires on a dangling object value —
a `:` immediately followed by end-of-input, e.g. `{"a":1,"b":` — a pattern no
bracket-balancing or comma-trimming rule can repair, because there is no
value to complete, only one to invent. It walks back from the colon to find
the key's raw text, looks it up via `schema->property(key)`, and (unless
`no_guess()` is set — see below) picks a default in priority order: the
schema's explicit `default` if it has one, else its first `enum` value, else
a value matching its first listed type (`""`, `0`, `false`, `[]`, `{}`,
`null`), or plain `null` if there's no schema or no matching property. This
intentionally only resolves **root-level** property names — extending it to
nested paths would need `RuleContext` to carry a JSON-pointer path, which
nothing currently tracks.

`x-no-guess` exists because "pick the first enum value" is a fine default
for a low-stakes field but a bad one for a status/decision field — the enum
order reflects how the schema author happened to write it, not any signal
about the correct outcome, and a repair layer that turns a truncated
response into `status: "accepted"` has silently manufactured a decision the
model never made (see the repair-vs-verification distinction this design
choice is drawn from: [arXiv:2607.18261](https://arxiv.org/abs/2607.18261)).
When a property's compiled schema has `no_guess() == true`,
`MissingValueRule::try_fix()` returns `std::nullopt` instead of proposing a
fix — same contract as any other rule declining. The engine then either
finds no other rule that explains the error and rethrows the original
`ParseError`, or `UnbalancedBracketsRule` closes the enclosing brackets first
(leaving the colon still dangling), which fails to parse on the next
iteration and *then* finds nothing to fix it. Either path ends in
`ParseError` propagating to the caller — never a fabricated value for that
property.

## Per-tool repair policy and validation reporting

`x-no-guess` is per-field. Two coarser controls exist for a caller managing
several `Repairer`s across several tool schemas, where some tools should
never be auto-repaired at all and others just need post-hoc visibility into
what a repair actually did:

- `RepairerBuilder::strict(bool)` (`repairer.hpp`/`repairer.cpp`) was present
  in the API from the start but, until this was wired up, was stored and
  never read — a dead flag. `run_repair()` in `repairer.cpp` now branches on
  `impl.strict`: when true, it calls `parse_strict()` directly and returns
  its result or lets `ParseError` propagate, never constructing a
  `RepairEngine` at all. This makes a strict `Repairer` behave identically
  to a plain strict parse — the per-tool "don't even try to repair this"
  switch — while keeping the same `Repairer`/`StreamingRepairer` API a
  non-strict caller uses, so a tool can move between the two policies
  without call-site changes. `StreamingRepairer::finish()` goes through the
  same `run_repair()`, so `strict(true)` applies to streaming sessions too;
  `feed()` is unaffected, since it already never invokes `RepairEngine`
  (see below).
- `RepairNote` (`repair/engine.hpp`) now carries the `AnomalyKind` of the
  rule that produced it, and `RepairEngine::repair()` (`repair/engine.cpp`)
  computes `RepairResult::has_fabricated_value` as `true` iff any note's
  `kind == AnomalyKind::MissingValue` — the only rule that invents a value
  rather than reformatting/relocating bytes already in the input. This is
  the softer counterpart to `strict()`: a non-strict `Repairer` still
  attempts every repair, but the caller can inspect
  `RepairResult::has_fabricated_value` afterward and apply its own
  fast-fail policy (reject, re-prompt, route to a domain verifier) for
  tools where a guessed field specifically — not a reformatted one — is
  unacceptable, without pre-annotating every property `x-no-guess`.

## Streaming contract

`StreamingRepairer::feed()` and `finish()` (`repairer.cpp`) are the one place
in the codebase where an architectural rule is enforced structurally rather
than by convention: `feed()` calls `parse_strict()` directly and only ever
returns a `FeedStatus` (`WellFormed` / `Pending`); it has no code path that
invokes `RepairEngine`, so it is *impossible* for it to apply a
truncation-style repair (auto-closing a string, filling a dangling value)
just because a chunk boundary happens to land mid-token. Only `finish()`
calls `run_repair()`. Deciding when no more data is coming — an explicit
end-of-stream signal, an idle timeout, a closed connection — is left to the
caller, since only the caller's transport actually knows that; the library
does not guess.

`feed()` re-parses the entire buffered-so-far text on every call to compute
its status. For many small chunks this is `O(n²)` total, which is the same
simplicity-over-incremental-parsing tradeoff the repair loop makes, and is
acceptable for the LLM-response-sized payloads this library targets — see
the comment above `StreamingRepairer::feed()` in `repairer.cpp` if that
tradeoff ever needs revisiting for larger documents.

## Testing strategy

Each layer has its own Catch2 file under `tests/`, matching the data-flow
order above: `test_buffer.cpp`, `test_lexer.cpp` (strict-parse correctness,
including malformed-input rejection), `test_repair_rules.cpp` (one fixture
per defect class, plus a combined-defects case and cycle/`max_iterations`
edge cases), `test_simd_classify.cpp` (differential — every compiled-in
backend against scalar), `test_schema.cpp`, `test_streaming.cpp`, and
`test_repairer_api.cpp` (the public façade: builder chaining, reuse,
copyability). CI (`.github/workflows/ci.yml`) runs all of it on Linux
(GCC, Clang), Windows (real MSVC `cl.exe`), and macOS on Apple Silicon —
the only place the NEON kernel is actually compiled and exercised, since
there's no ARM64 machine in local development.

`benchmarks/` is separate from `tests/` on purpose: it's opt-in
(`-DMLJSONREPAIR_BUILD_BENCHMARKS=ON`), never registered with `ctest`, and
answers "how fast," not "is it correct" — see the SIMD dispatch section
above for why that distinction matters here specifically.
