#pragma once

#include <testcoe/grid_listener.hpp>
#include <testcoe/signal_handler.hpp>
#include <testcoe/utils/terminal.hpp>
#include <string>

// A wrong call (run() before init(), an empty name or filter) prints "Error: <reason>" and returns 1.
//
// The run functions also fail when:
// - No test is selected, such as a stale name, only DISABLED_ tests or an empty shard. Plain Google Test returns 0.
//   With your own init(), --gtest_help and --gtest_list_tests run no tests and still return 0.
// - SetUpTestSuite(), TearDownTestSuite() or a global environment fails, the summary lists it.
// - A test or a global environment skips and TESTCOE_SKIPPED_AS_FAILED is set (not empty or "0").
//   Without it, skips don't change the result. A test skipped because its suite or global setup failed counts
//   as failed.
//
// With --gtest_repeat or GTEST_REPEAT the grid and counts show the last round.
// Failures from every round still count and are listed with their round. With TESTCOE_SKIPPED_AS_FAILED, so do skips.
//
// While tests run, their stdout (std::cout, printf, std::print) is discarded and std::cerr is hidden.
// Other writes to stderr, such as fprintf(stderr, ...), stay visible.
namespace testcoe
{
    void init();
    // Takes Google Test's --gtest_* flags, which gtest_discover_tests and IDE test runners need.
    // A null argc or argv prints the reason and leaves testcoe uninitialized.
    void init(int *argc, char **argv);

    bool is_initialized();

    int run();
    int run(const std::string &test_filter);
    int run_suite(const std::string &suite_name);
    int run_test(const std::string &suite_name, const std::string &test_name);

    // init() and run() with the flags --help, --list, --suite=NAME, --test=SUITE.TEST and --repeat=N.
    // Call it instead of them, and don't call ::testing::InitGoogleTest() first.
    // --suite and --test take exact names (use GTEST_FILTER for patterns), --repeat wins over GTEST_REPEAT.
    // An unknown argument or a bad value returns 1 before any test runs, --gtest_* flags included.
    // Google Test's GTEST_* environment variables still work.
    // testcoe's own main() calls this. A main() in your sources or libraries, or GTest::gmock_main, replaces it.
    int run_main(int argc, char **argv);
    bool describe_suite(std::string suite_name, std::string description);
} // namespace testcoe

// Adds a description to a suite in the --help list. Goes at file scope in a test file.
// For TEST_P and typed suites, pass the plain suite name, without a prefix or index.
#define TESTCOE_DESCRIBE_SUITE(suite, description)                                                                     \
    [[maybe_unused]] static const bool testcoe_described_##suite = ::testcoe::describe_suite(#suite, description)
