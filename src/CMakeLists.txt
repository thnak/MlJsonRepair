# Per-ISA SIMD object libraries. Each gets its own compile flags (required
# on MSVC, where /arch:AVX2 only applies at TU granularity — there's no
# per-function target attribute like GCC/Clang has); the main library links
# whichever ones apply to this platform. Unrelated-architecture object libs
# are never added to the build graph at all, rather than compiled and
# `#ifdef`-guarded, so there are no dangling symbols.
set(MLJSONREPAIR_SIMD_OBJECT_LIBS "")

if(MLJSONREPAIR_ENABLE_SIMD AND NOT MLJSONREPAIR_FORCE_SCALAR)
    if(MLJSONREPAIR_ARCH_X86)
        add_library(mljsonrepair_simd_sse2 OBJECT simd/classify_sse2.cpp)
        add_library(mljsonrepair_simd_avx2 OBJECT simd/classify_avx2.cpp)
        foreach(simd_target mljsonrepair_simd_sse2 mljsonrepair_simd_avx2)
            target_include_directories(${simd_target} PRIVATE ${PROJECT_SOURCE_DIR}/include)
            target_compile_features(${simd_target} PRIVATE cxx_std_23)
            target_compile_definitions(${simd_target} PRIVATE MLJSONREPAIR_HAS_X86_SIMD=1)
        endforeach()
        if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
            target_compile_options(mljsonrepair_simd_avx2 PRIVATE /arch:AVX2)
            # SSE2 is the x86-64 baseline; no flag needed for that TU.
        else()
            target_compile_options(mljsonrepair_simd_sse2 PRIVATE -msse2)
            target_compile_options(mljsonrepair_simd_avx2 PRIVATE -mavx2 -mbmi -mbmi2)
        endif()
        list(APPEND MLJSONREPAIR_SIMD_OBJECT_LIBS mljsonrepair_simd_sse2 mljsonrepair_simd_avx2)
    elseif(MLJSONREPAIR_ARCH_ARM64)
        add_library(mljsonrepair_simd_neon OBJECT simd/classify_neon.cpp)
        target_include_directories(mljsonrepair_simd_neon PRIVATE ${PROJECT_SOURCE_DIR}/include)
        target_compile_features(mljsonrepair_simd_neon PRIVATE cxx_std_23)
        target_compile_definitions(mljsonrepair_simd_neon PRIVATE MLJSONREPAIR_HAS_NEON=1)
        list(APPEND MLJSONREPAIR_SIMD_OBJECT_LIBS mljsonrepair_simd_neon)
    endif()
endif()

add_library(mljsonrepair
    mljsonrepair.cpp
    value.cpp
    buffer.cpp
    lexer.cpp
    schema.cpp
    repairer.cpp
    simd/classify_scalar.cpp
    simd/dispatch.cpp
    repair/engine.cpp
    repair/rules/string_rules.cpp
    repair/rules/structural_rules.cpp
    repair/rules/literal_rules.cpp
    repair/rules/wrapper_rules.cpp
    repair/rules/schema_rules.cpp
    repair/rules/registry.cpp
)
add_library(MlJsonRepair::mljsonrepair ALIAS mljsonrepair)

target_include_directories(mljsonrepair
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_compile_features(mljsonrepair PUBLIC cxx_std_23)

if(MLJSONREPAIR_SIMD_OBJECT_LIBS)
    target_link_libraries(mljsonrepair PRIVATE ${MLJSONREPAIR_SIMD_OBJECT_LIBS})
    if(MLJSONREPAIR_ARCH_X86)
        target_compile_definitions(mljsonrepair PRIVATE MLJSONREPAIR_HAS_X86_SIMD=1)
    elseif(MLJSONREPAIR_ARCH_ARM64)
        target_compile_definitions(mljsonrepair PRIVATE MLJSONREPAIR_HAS_NEON=1)
    endif()
endif()

if(MSVC)
    target_compile_options(mljsonrepair PRIVATE /W4 /permissive-)
else()
    target_compile_options(mljsonrepair PRIVATE -Wall -Wextra -Wpedantic)
endif()
