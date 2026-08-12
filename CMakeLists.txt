cmake_minimum_required(VERSION 3.21)

project(MlJsonRepair
    VERSION 0.1.0
    DESCRIPTION "Schema-aware, streaming JSON repair library for LLM output"
    LANGUAGES CXX
)

option(MLJSONREPAIR_BUILD_TESTS "Build MlJsonRepair unit tests" ${PROJECT_IS_TOP_LEVEL})
option(MLJSONREPAIR_BUILD_EXAMPLES "Build MlJsonRepair examples" ${PROJECT_IS_TOP_LEVEL})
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

if(MLJSONREPAIR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(MLJSONREPAIR_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
