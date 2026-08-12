#pragma once

// Umbrella public header. Individual components are added here as each
// phase lands.

#include "mljsonrepair/anomaly.hpp"
#include "mljsonrepair/buffer.hpp"
#include "mljsonrepair/lexer.hpp"
#include "mljsonrepair/repair/engine.hpp"
#include "mljsonrepair/repair/rules/rules.hpp"
#include "mljsonrepair/repairer.hpp"
#include "mljsonrepair/schema.hpp"
#include "mljsonrepair/simd/classify.hpp"
#include "mljsonrepair/value.hpp"

#define MLJSONREPAIR_VERSION_MAJOR 0
#define MLJSONREPAIR_VERSION_MINOR 1
#define MLJSONREPAIR_VERSION_PATCH 0

namespace mljsonrepair {

// Returns the library's semantic version string, e.g. "0.1.0".
[[nodiscard]] const char* version() noexcept;

} // namespace mljsonrepair
