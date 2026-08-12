# Catch2 is fetched once at the root (shared with benchmarks/); see the
# comment there.

add_executable(mljsonrepair_tests
    test_version.cpp
    test_buffer.cpp
    test_lexer.cpp
    test_repairer_api.cpp
    test_repair_rules.cpp
    test_simd_classify.cpp
    test_schema.cpp
    test_streaming.cpp
)

target_link_libraries(mljsonrepair_tests
    PRIVATE
        mljsonrepair
        Catch2::Catch2WithMain
)

include(Catch)
catch_discover_tests(mljsonrepair_tests)
