# Supported repairs

What MlJsonRepair can fix, mapped to the rule that fixes it. Every "in" /
"out" pair below was produced by actually running it through `Repairer`
(default `Repairer::builder().build()` unless a schema is noted) and
printing `RepairResult::value.dump()` — none of this is hand-traced.

For how these rules are ordered and why (so two rules that could both match
the same failure don't conflict), see [ARCHITECTURE.md](ARCHITECTURE.md#rule-priority).

## Structural defects

| Issue | Rule | In | Out |
| --- | --- | --- | --- |
| Unterminated string (buffer ends mid-string) | `UnterminatedStringRule` | `{"name": "Ada` | `{"name":"Ada"}` |
| Missing closing brace | `UnbalancedBracketsRule` | `{"a":1` | `{"a":1}` |
| Missing closing bracket | `UnbalancedBracketsRule` | `[1,2,3` | `[1,2,3]` |
| Multiple levels of missing nesting (closed in one fix, any depth) | `UnbalancedBracketsRule` | `{"a":[1,2` | `{"a":[1,2]}` |
| Trailing comma before `}` | `TrailingCommaRule` | `{"a":1,}` | `{"a":1}` |
| Trailing comma before `]` | `TrailingCommaRule` | `[1,2,]` | `[1,2]` |
| Trailing comma with no closer at all yet (two rules, two passes: bracket closed first, then the now-adjacent comma removed) | `UnbalancedBracketsRule` + `TrailingCommaRule` | `[1,2,` | `[1,2]` |
| Trailing prose/text after a complete value | `TrailingGarbageRule` | `{"a":1} that's the answer` | `{"a":1}` |

## Non-standard syntax LLMs commonly produce

| Issue | Rule | In | Out |
| --- | --- | --- | --- |
| Unquoted object keys | `UnquotedKeyRule` | `{name: "Ada", age: 30}` | `{"name":"Ada","age":30}` |
| Single-quoted strings | `SingleQuotedStringRule` | `{'name': 'Ada'}` | `{"name":"Ada"}` |
| Single-quoted string containing an embedded `"` (re-escaped, not left dangling) | `SingleQuotedStringRule` | `{'quote': 'she said "hi"'}` | `{"quote":"she said \"hi\""}` |
| Python literals `True`/`False`/`None` | `PythonLiteralRule` | `{"active": True, "deleted": False, "meta": None}` | `{"active":true,"deleted":false,"meta":null}` |
| Response wrapped in a Markdown code fence | `MarkdownFenceOpenRule` (+ `TrailingGarbageRule` for the closing fence) | ` ```json\n{"a":1}\n``` ` | `{"a":1}` |
| `// line` comment | `CommentRule` | `{"a":1 // trailing note\n}` | `{"a":1}` |
| `/* block */` comment | `CommentRule` | `{/* leading note */ "a":1}` | `{"a":1}` |

## Multiple simultaneous defects

The engine re-parses from scratch after every single fix, so unrelated
defects anywhere in the document are cleaned up one per pass without any
rule needing to know about the others:

| In | Out |
| --- | --- |
| `{'a': 1, 'b': 2,` (single quotes, trailing comma, missing brace — 3 rules, 3 passes) | `{"a":1,"b":2}` |

## Schema-guided repairs (need `.schema(...)` on the builder)

A dangling object value — a `:` with nothing after it because the input
was cut off exactly there, e.g. `{"a":1,"b":` — can't be fixed by balancing
brackets or trimming commas: there's no value to complete, only one to
invent. `MissingValueRule` invents one, using the schema's `properties`
entry for that key (root-level keys only) to pick a value instead of
guessing `null`, in this priority order: an explicit `default` if the
schema gives one, else the first `enum` value, else a value matching the
first listed `type`.

| Schema for the key | In | Out |
| --- | --- | --- |
| *(none)* | `{"age":` | `{"age":null}` |
| `{"type": "string"}` | `{"name":` | `{"name":""}` |
| `{"type": "integer"}` | `{"age":` | `{"age":0}` |
| `{"type": "boolean"}` | `{"active":` | `{"active":false}` |
| `{"type": "array"}` | `{"tags":` | `{"tags":[]}` |
| `{"type": "object"}` | `{"meta":` | `{"meta":{}}` |
| `{"enum": ["active", "inactive"]}` | `{"status":` | `{"status":"active"}` (first enum value) |
| `{"type": "integer", "default": 21}` | `{"age":` | `{"age":21}` (explicit default wins over the type-based one) |
| `{"enum": ["accepted", "rejected"], "default": "rejected"}` | `{"status":` | `{"status":"rejected"}` (explicit default wins over "first enum value") |

### Don't let a fabricated default become a decision

`MissingValueRule`'s enum/type defaults exist to unblock harmless,
low-stakes fields (a `unit` that defaults to `"celsius"`, a `tags` that
defaults to `[]`) — not to guess the outcome of a status or decision
field. Picking "the first enum value" is an artifact of schema-author
ordering, not a signal about what actually happened; if that enum is
something like `["accepted", "needs_clarification", "rejected_safety"]`,
a truncated response would silently repair into whichever status happens
to be listed first, which downstream code may then execute as if the
model had actually decided it. This mirrors a finding from
[arXiv:2607.18261](https://arxiv.org/abs/2607.18261) ("When JSON Is Not
Enough"): schema-valid output is not the same as safe or faithful output,
and a repair layer that only checks shape can manufacture exactly this
kind of false decision.

For any property where a fabricated value would be unsafe to execute on,
mark it `"x-no-guess": true` in the schema so `MissingValueRule` refuses
to invent one — the repair loop then reports the original error instead
of silently filling it in, and the caller (or a downstream domain
verifier) sees a real failure rather than a plausible-looking guess.

| Schema for the key | In | Result |
| --- | --- | --- |
| `{"enum": ["accepted", "rejected"], "x-no-guess": true}` | `{"status":` | `ParseError` — no value invented |

## Not every tool should be repaired the same way

`x-no-guess` controls one field at a time. Two coarser mechanisms exist for
callers building multiple `Repairer`s for multiple tools/schemas, where
some tools are fine to auto-repair and others are not:

- **`Repairer::builder().strict(true)`** — the per-tool "safe to auto-repair
  or not" switch. A strict `Repairer` never runs the repair loop at all: it
  behaves exactly like a plain strict parse, throwing `ParseError` on any
  malformed input instead of attempting a fix. Build a strict `Repairer` for
  a tool where no repair — not even a trailing-comma trim — is acceptable,
  and a non-strict one (the default) for tools where availability is worth
  the trade. Both share the same `Repairer`/`RepairResult` API, so a caller
  can switch a tool between the two policies without changing call sites.
- **`RepairResult::has_fabricated_value`** — for tools that *do* allow
  repair, this reports (after the fact) whether any applied fix invented a
  value rather than merely reformatting one the model already produced.
  Each `RepairResult::repairs` entry also carries a `kind`
  (`AnomalyKind::MissingValue` for a fabricated value; every other kind is a
  syntax-only fix), so a caller can inspect exactly which repairs happened
  without parsing free-text descriptions. This is the mechanism for a
  fast-fail policy that doesn't require pre-declaring `x-no-guess` on every
  field: run the repair, then reject/re-prompt if
  `has_fabricated_value` is true and this particular tool call can't
  tolerate a guessed field.

```cpp
Repairer safe_tool = Repairer::builder().schema(order_schema).build();
RepairResult result = safe_tool.repair(model_output);
if (result.has_fabricated_value) {
    // A field was invented, not produced by the model — don't execute
    // this as a real transaction; re-prompt or route to a human/verifier.
}
```

## What it deliberately does not try to fix

- **Whether a repaired value is the *right* value** — this library repairs
  *shape*: valid JSON, conformant to the declared type/enum/required
  constraints. It has no notion of business rules, so it cannot tell "the
  order is missing a value" from "the model was about to reject this
  order and got cut off first." `x-no-guess` (above) only stops it from
  fabricating a value for a marked field; it does not add any actual
  verification. Treat a `Repairer`/`StreamingRepairer` as the first layer
  of a contract stack, not the whole stack — pair it with a domain
  verifier before executing repaired output as a real transaction.
- **Genuinely unrecoverable input** — e.g. `}}}}`, or more distinct defects
  than `max_iterations` allows for (default 8, configurable via
  `RepairerBuilder::max_iterations()`) — raises `ParseError` rather than
  guessing. `RepairResult::was_malformed` and `RepairResult::repairs` tell
  you whether (and how) a successful repair happened.
- **Nested dangling values** — `MissingValueRule` only resolves *root-level*
  property names against the schema; a dangling value nested inside a
  sub-object falls back to `null` rather than a type-aware default (see
  [ARCHITECTURE.md](ARCHITECTURE.md#schema-subset-and-disambiguation)).
- **Full JSON Schema** — `$ref`, `allOf`, `anyOf`, `oneOf`, and `not` are
  rejected outright with `SchemaError` at `build()` time rather than
  silently ignored, so a schema author never has a false sense that an
  unsupported constraint is being enforced.
- **Truncation mid-stream, before you say so** — `StreamingRepairer::feed()`
  never applies any of the repairs above; only `finish()` does. See
  [ARCHITECTURE.md](ARCHITECTURE.md#streaming-contract).
