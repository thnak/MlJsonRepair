# Catch2 is fetched once at the root (shared with tests/); see the comment
# there. Benchmarks use Catch2's built-in BENCHMARK() support rather than a
# separate benchmarking dependency.
add_executable(mljsonrepair_benchmarks
    bench_classify.cpp
    bench_repair.cpp
    bench_schema_reuse.cpp
)

target_link_libraries(mljsonrepair_benchmarks
    PRIVATE
        mljsonrepair
        Catch2::Catch2WithMain
)

target_compile_features(mljsonrepair_benchmarks PRIVATE cxx_std_23)

# Not registered with ctest_discover_tests: this is a manually-run,
# opt-in executable (`MLJSONREPAIR_BUILD_BENCHMARKS=ON`), not a correctness
# check, so it never runs as part of `ctest`.
