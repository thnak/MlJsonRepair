#include <catch2/catch_test_macros.hpp>

#include "mljsonrepair/lexer.hpp"
#include "mljsonrepair/repairer.hpp"

using namespace mljsonrepair;

TEST_CASE("feed reports Pending while the buffered JSON is incomplete", "[streaming]") {
    Repairer repairer = Repairer::builder().build();
    StreamingRepairer session = repairer.open_stream();

    REQUIRE(session.feed(R"({"a":)") == FeedStatus::Pending);
    REQUIRE(session.feed("1") == FeedStatus::Pending);
    REQUIRE(session.feed("}") == FeedStatus::WellFormed);

    RepairResult result = session.finish();
    REQUIRE(result.value.find("a")->as_number() == 1.0);
    REQUIRE_FALSE(result.was_malformed);
}

TEST_CASE("feed does not apply truncation-style repairs mid-stream", "[streaming]") {
    Repairer repairer = Repairer::builder().build();
    StreamingRepairer session = repairer.open_stream();

    // An unterminated string mid-stream is exactly the ambiguous case: more
    // data may still close it. feed() must only report status, never
    // silently "fix" it the way finish() eventually will.
    REQUIRE(session.feed(R"({"name": "Ad)") == FeedStatus::Pending);
    REQUIRE(session.feed("a") == FeedStatus::Pending); // still open, more could follow
    REQUIRE(session.feed("\"}") == FeedStatus::WellFormed);

    RepairResult result = session.finish();
    REQUIRE(result.value.find("name")->as_string() == "Ada");
    REQUIRE_FALSE(result.was_malformed);
}

TEST_CASE("finish() applies the full repair loop to a genuinely truncated stream", "[streaming]") {
    Repairer repairer = Repairer::builder().build();
    StreamingRepairer session = repairer.open_stream();

    REQUIRE(session.feed(R"({"a":1,"b":[1,2)") == FeedStatus::Pending);

    RepairResult result = session.finish();
    REQUIRE(result.was_malformed);
    REQUIRE(result.value.find("a")->as_number() == 1.0);
    REQUIRE(result.value.find("b")->as_array().size() == 2);
}

TEST_CASE("finish() can be called early by the caller to force a decision", "[streaming]") {
    // Models a caller whose transport closed without a clean end-of-stream
    // signal: it decides "no more data is coming" and calls finish() itself
    // rather than the library guessing from an idle timeout.
    Repairer repairer = Repairer::builder().build();
    StreamingRepairer session = repairer.open_stream();
    REQUIRE(session.feed(R"({"status": "ok)") == FeedStatus::Pending); // still mid-string

    RepairResult result = session.finish();
    REQUIRE(result.was_malformed);
    REQUIRE(result.value.find("status")->as_string() == "ok");
}

TEST_CASE("streaming session is bound to the parent Repairer's compiled schema", "[streaming]") {
    Repairer repairer = Repairer::builder()
                             .schema(R"({"properties":{"age":{"type":"integer"}}})")
                             .build();
    StreamingRepairer session = repairer.open_stream();
    REQUIRE(session.feed(R"({"age":)") == FeedStatus::Pending);

    RepairResult result = session.finish();
    REQUIRE(result.value.find("age")->as_number() == 0.0);
}

TEST_CASE("strict(true) makes finish() throw instead of repairing a truncated stream", "[streaming]") {
    Repairer repairer = Repairer::builder().strict(true).build();
    StreamingRepairer session = repairer.open_stream();
    REQUIRE(session.feed(R"({"a":1,"b":[1,2)") == FeedStatus::Pending);

    REQUIRE_THROWS_AS(session.finish(), ParseError);
}

TEST_CASE("strict(true) still lets finish() succeed once the stream is already well-formed", "[streaming]") {
    Repairer repairer = Repairer::builder().strict(true).build();
    StreamingRepairer session = repairer.open_stream();
    REQUIRE(session.feed(R"({"a":1})") == FeedStatus::WellFormed);

    RepairResult result = session.finish();
    REQUIRE(result.value.find("a")->as_number() == 1.0);
    REQUIRE_FALSE(result.was_malformed);
}

TEST_CASE("a Repairer can open multiple independent streaming sessions", "[streaming]") {
    Repairer repairer = Repairer::builder().build();

    StreamingRepairer first = repairer.open_stream();
    StreamingRepairer second = repairer.open_stream();

    REQUIRE(first.feed(R"({"x":1})") == FeedStatus::WellFormed);
    REQUIRE(second.feed(R"({"y":2})") == FeedStatus::WellFormed);

    REQUIRE(first.finish().value.find("x")->as_number() == 1.0);
    REQUIRE(second.finish().value.find("y")->as_number() == 2.0);
}
