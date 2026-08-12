# Detects the target architecture family so src/CMakeLists.txt can decide
# which SIMD backend object libraries (SSE2/AVX2 vs NEON) to add to the build
# graph. Unrelated ISA object libraries are excluded entirely rather than
# built and `#ifdef`-guarded, so no dangling symbols on the wrong platform.

if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|X86_64|X86|x86|i[3-6]86)$")
    set(MLJSONREPAIR_ARCH_X86 TRUE)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|AArch64|arm64|ARM64)$")
    set(MLJSONREPAIR_ARCH_ARM64 TRUE)
else()
    set(MLJSONREPAIR_ARCH_UNKNOWN TRUE)
endif()

message(STATUS
    "MlJsonRepair: CMAKE_SYSTEM_PROCESSOR='${CMAKE_SYSTEM_PROCESSOR}' "
    "(x86=${MLJSONREPAIR_ARCH_X86}, arm64=${MLJSONREPAIR_ARCH_ARM64})"
)
