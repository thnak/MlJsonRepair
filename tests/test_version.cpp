#include <string>

#include <catch2/catch_test_macros.hpp>

#include "mljsonrepair/mljsonrepair.hpp"

TEST_CASE("version() returns the expected semantic version string", "[version]") {
    REQUIRE(std::string(mljsonrepair::version()) == "0.1.0");
}
