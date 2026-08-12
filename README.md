# MlJsonRepair

A C++23 library for schema-aware repair of malformed JSON produced by LLMs, with streaming input support and SIMD-accelerated scanning.

## Features

- **Repair layer loop**: an iterative engine that detects and fixes common LLM JSON defects — unterminated strings, missing brackets/braces, trailing commas, unquoted keys, single-quoted strings, Python literals (`True`/`False`/`None`), markdown code fences, `//`/`/* */` comments, and trailing prose after a complete value — re-parsing from scratch after each fix until the document is valid, a fix would undo an earlier one, or no rule can explain the remaining error.
- **Schema-aware repair**: an optional JSON Schema subset (`type`, `required`, `properties`, `items`, `enum`) disambiguates fixes a schema-blind repair can't make on its own — e.g. filling a dangling object value (`{"age":` with nothing after the colon) with a type- or enum-appropriate default instead of `null`.
- **Streaming**: feed input incrementally with `StreamingRepairer::feed()`, which reports whether the buffered-so-far text is already well-formed or still pending — without ever applying a truncation-style repair mid-stream, since more data might still complete it. Only an explicit `finish()` call runs the full repair loop.
- **SIMD scanning**: the lexer's byte-classification layer is runtime-dispatched to SSE2/AVX2 (x86) or NEON (ARM) backends, each verified against a scalar reference in differential tests, with the scalar path always available as a fallback.
- **Fluent, reusable API**: compile a schema once via `Repairer::builder()`, then reuse the resulting `Repairer` across many `repair()` calls — built for agent frameworks that repeatedly validate/repair tool-call JSON against a fixed parameter schema without paying schema-compilation cost on every call.

## Usage

```cpp
#include "mljsonrepair/mljsonrepair.hpp"

using namespace mljsonrepair;

// Build once — e.g. at agent/tool registration time — and reuse.
Repairer repairer = Repairer::builder()
    .schema(R"({"properties": {"unit": {"enum": ["celsius", "fahrenheit"]}}})")
    .build();

RepairResult result = repairer.repair(R"({unit: 'celsius',)"); // trailing comma, unquoted key, single quotes, missing brace
// result.value.dump() == R"({"unit":"celsius"})"
```

See `examples/` for a one-shot repair, a streaming session with `feed()`/`finish()`, and the agent-tool-call reuse pattern the fluent API is built around. See [docs/SUPPORTED_REPAIRS.md](docs/SUPPORTED_REPAIRS.md) for a verified before/after table of every defect class it fixes, and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for how the repair loop, SIMD dispatch, and schema-guided disambiguation actually work under the hood.

## Building

Requires CMake 3.21+ and a C++23 compiler.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

Build options:

| Option | Default | Description |
| --- | --- | --- |
| `MLJSONREPAIR_BUILD_TESTS` | `ON` (top-level builds) | Build the Catch2 unit test suite. |
| `MLJSONREPAIR_BUILD_EXAMPLES` | `ON` (top-level builds) | Build the example programs in `examples/`. |
| `MLJSONREPAIR_ENABLE_SIMD` | `ON` | Enable SIMD-accelerated scanning backends. |
| `MLJSONREPAIR_FORCE_SCALAR` | `OFF` | Force the scalar backend even when SIMD is available. |

## License

MIT — see [LICENSE](LICENSE).
