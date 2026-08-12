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
entry for that key (root-level keys only) to pick a type- or
enum-appropriate default instead of guessing `null`.

| Schema for the key | In | Out |
| --- | --- | --- |
| *(none)* | `{"age":` | `{"age":null}` |
| `{"type": "string"}` | `{"name":` | `{"name":""}` |
| `{"type": "integer"}` | `{"age":` | `{"age":0}` |
| `{"type": "boolean"}` | `{"active":` | `{"active":false}` |
| `{"type": "array"}` | `{"tags":` | `{"tags":[]}` |
| `{"type": "object"}` | `{"meta":` | `{"meta":{}}` |
| `{"enum": ["active", "inactive"]}` | `{"status":` | `{"status":"active"}` (first enum value) |

## What it deliberately does not try to fix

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
