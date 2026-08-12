cmake_minimum_required(VERSION 3.21)

project(MlJsonRepair
    VERSION 0.1.0
    DESCRIPTION "Schema-aware, streaming JSON repair library for LLM output"
    LANGUAGES CXX
)

option(MLJSONREPAIR_BUILD_TESTS "Build MlJsonRepair unit tests" ${PROJECT_IS_TOP_LEVEL})
option(MLJSONREPAIR_BUILD_EXAMPLES "Build MlJsonRepair examples" ${PROJECT_IS_TOP_LEVEL})
option(MLJSONREPAIR_BUILD_BENCHMARKS "Build MlJsonRepair benchmarks" OFF)
option(MLJSONREPAIR_ENABLE_SIMD "Enable SIMD-accelerated scanning backends" ON)
option(MLJSONREPAIR_FORCE_SCALAR "Force scalar-only backend even if SIMD is available" OFF)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(DetectArch)

add_subdirectory(src)

# Catch2 is a test-only dependency (never linked into the mljsonrepair
# library itself), fetched once here so tests/ and benchmarks/ — which use
# Catch2's built-in BENCHMARK() support rather than pulling in a separate
# benchmarking dependency — can both consume it without duplicating the
# FetchContent declaration.
if(MLJSONREPAIR_BUILD_TESTS OR MLJSONREPAIR_BUILD_BENCHMARKS)
    include(FetchContent)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.7.1
    )
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif()

if(MLJSONREPAIR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(MLJSONREPAIR_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(MLJSONREPAIR_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()
