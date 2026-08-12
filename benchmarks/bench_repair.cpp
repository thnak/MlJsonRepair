#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mljsonrepair/repairer.hpp"

using namespace mljsonrepair;

TEST_CASE("Repairer::repair() throughput by defect count", "[benchmark][repair]") {
    Repairer repairer = Repairer::builder().build();

    BENCHMARK("well-formed JSON (repair loop takes the fast path)") {
        return repairer.repair(R"({"name":"Ada","age":30,"tags":["a","b","c"]})").value.dump();
    };

    BENCHMARK("single defect (missing closing brace, one extra pass)") {
        return repairer.repair(R"({"name":"Ada","age":30)").value.dump();
    };

    BENCHMARK("multiple combined defects (unquoted key, single quotes, "
              "Python literal, missing brace — four extra passes)") {
        return repairer.repair(R"({name: 'Ada', "age": 30, "active": True,)").value.dump();
    };
}
