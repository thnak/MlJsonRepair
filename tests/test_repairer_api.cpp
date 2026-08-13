#include <catch2/catch_test_macros.hpp>

#include "mljsonrepair/lexer.hpp"
#include "mljsonrepair/repairer.hpp"

using namespace mljsonrepair;

TEST_CASE("Repairer builder produces a working repairer for well-formed JSON", "[repairer]") {
    Repairer repairer = Repairer::builder().max_iterations(4).strict(false).build();

    RepairResult first = repairer.repair(R"({"name":"Ada"})");
    REQUIRE(first.value.find("name")->as_string() == "Ada");
    REQUIRE_FALSE(first.was_malformed);

    RepairResult second = repairer.repair(R"([1,2,3])");
    REQUIRE(second.value.as_array().size() == 3);
}

TEST_CASE("Repairer is reusable across many repair() calls", "[repairer]") {
    Repairer repairer = Repairer::builder().schema(R"({"type":"object"})").build();

    for (int i = 0; i < 5; ++i) {
        RepairResult result = repairer.repair(R"({"n":)" + std::to_string(i) + "}");
        REQUIRE(result.value.find("n")->as_number() == static_cast<double>(i));
    }
}

TEST_CASE("Repairer is copyable and copies behave identically", "[repairer]") {
    Repairer repairer = Repairer::builder().build();
    Repairer copy = repairer;

    REQUIRE(repairer.repair("1").value.as_number() == 1.0);
    REQUIRE(copy.repair("1").value.as_number() == 1.0);
}

TEST_CASE("Repairer streaming session parses once finished", "[repairer]") {
    Repairer repairer = Repairer::builder().build();
    StreamingRepairer session = repairer.open_stream();
    REQUIRE(session.feed(R"({"a":)") == FeedStatus::Pending);
    REQUIRE(session.feed("1}") == FeedStatus::WellFormed);

    RepairResult result = session.finish();
    REQUIRE(result.value.find("a")->as_number() == 1.0);
}

TEST_CASE("strict(true) repairs well-formed JSON normally", "[repairer]") {
    Repairer repairer = Repairer::builder().strict(true).build();
    RepairResult result = repairer.repair(R"({"a":1})");
    REQUIRE(result.value.find("a")->as_number() == 1.0);
    REQUIRE_FALSE(result.was_malformed);
}

TEST_CASE("strict(true) throws instead of repairing malformed JSON", "[repairer]") {
    Repairer repairer = Repairer::builder().strict(true).build();
    REQUIRE_THROWS_AS(repairer.repair(R"({"a":1,})"), ParseError);   // trailing comma
    REQUIRE_THROWS_AS(repairer.repair(R"({"a":1)"), ParseError);     // missing brace
    REQUIRE_THROWS_AS(repairer.repair(R"({'a': 1})"), ParseError);   // single quotes
}

TEST_CASE("strict(false) (the default) still repairs malformed JSON", "[repairer]") {
    Repairer repairer = Repairer::builder().strict(false).build();
    RepairResult result = repairer.repair(R"({"a":1,})");
    REQUIRE(result.was_malformed);
    REQUIRE(result.value.find("a")->as_number() == 1.0);
}
