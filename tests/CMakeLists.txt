include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.7.1
)
FetchContent_MakeAvailable(Catch2)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)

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
