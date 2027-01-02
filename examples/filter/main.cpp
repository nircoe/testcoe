#include <testcoe.hpp>
#include <gtest/gtest.h>
#include <cstddef>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

extern bool g_fail_suite_setup;
extern bool g_fail_suite_teardown;
extern bool g_fail_first_round;
extern bool g_skip_first_round;
extern bool g_slow_first_round;
extern bool g_throw_in_addition;
extern bool g_expect_fast_style;

class skip_environment : public ::testing::Environment
{
public:
    void SetUp() override { GTEST_SKIP() << "No device on this machine, skipping all tests"; }
};

class fail_environment : public ::testing::Environment
{
public:
    void SetUp() override { FAIL() << "Global setup failed"; }
};

class fail_teardown_environment : public ::testing::Environment
{
public:
    // Not fatal, a fatal one would skip every test of the later --gtest_repeat rounds
    void TearDown() override { ADD_FAILURE() << "Global teardown failed"; }
};

void print_help()
{
    std::cout << "Usage: ./filter_example [options]" << std::endl;
    std::cout << "Options:" << std::endl;
    std::cout << "  --help           Display this help message" << std::endl;
    std::cout << "  --all            Run all tests (default)" << std::endl;
    std::cout << "  --suite=NAME     Run only the specified test suite" << std::endl;
    std::cout << "  --suites=A,B     Run each listed suite as a separate run, in order" << std::endl;
    std::cout << "  --test=SUITE.TEST Run only the specified test" << std::endl;
    std::cout << "  --fail-first-round Make MathSuite.Addition fail on its first run only" << std::endl;
    std::cout << "  --skip-first-round Make MathSuite.Subtraction skip on its first run only" << std::endl;
    std::cout << "  --slow-first-round Make MathSuite.Multiplication slow on its first run only" << std::endl;
    std::cout << "  --fail-suite-setup Make SetupSuite's SetUpTestSuite() fail" << std::endl;
    std::cout << "  --fail-suite-teardown Make SetupSuite's TearDownTestSuite() fail" << std::endl;
    std::cout << "  --skip-global-setup Skip every test from a global environment" << std::endl;
    std::cout << "  --fail-global-setup Make a global environment's SetUp() fail" << std::endl;
    std::cout << "  --fail-global-teardown Make a global environment's TearDown() fail" << std::endl;
    std::cout << "  --catch-throw    Make MathSuite.Addition throw, and catch it in main()" << std::endl;
    std::cout << "  --expect-fast-style Make DeathSuite.Exit fail unless the death test style is fast" << std::endl;
    std::cout << "  --filter-before-init Set the filter to StringSuite.* before testcoe::init()" << std::endl;
    std::cout << "  --init-without-arguments Call testcoe::init() without argc and argv" << std::endl;
    std::cout << std::endl;
}

int main(int argc, char **argv)
{
    std::cout << "==================================================" << std::endl;
    std::cout << "  testcoe Test Filtering Example" << std::endl;
    std::cout << "==================================================" << std::endl;
    std::cout << std::endl;
    std::cout << "This example demonstrates testcoe's test filtering capabilities." << std::endl;
    std::cout << "You can run all tests, a specific test suite, or a single test." << std::endl;
    std::cout << std::endl;

    // These two change how testcoe starts, so they are read before init()
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--filter-before-init")
            GTEST_FLAG_SET(filter, "StringSuite.*");
        else if (arg == "--init-without-arguments")
            testcoe::init();
    }

    // Ignored after init() without arguments
    testcoe::init(&argc, argv);

    bool show_help = false;
    bool run_all = true;
    std::string suite_name;
    std::string test_name;
    std::vector<std::string> suite_names;

    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];

        if (arg == "--help")
            show_help = true;
        else if (arg == "--all")
            run_all = true;
        else if (arg == "--fail-first-round")
            g_fail_first_round = true;
        else if (arg == "--skip-first-round")
            g_skip_first_round = true;
        else if (arg == "--slow-first-round")
            g_slow_first_round = true;
        else if (arg == "--catch-throw")
            g_throw_in_addition = true;
        else if (arg == "--expect-fast-style")
            g_expect_fast_style = true;
        else if (arg == "--fail-suite-setup")
            g_fail_suite_setup = true;
        else if (arg == "--fail-suite-teardown")
            g_fail_suite_teardown = true;
        else if (arg == "--skip-global-setup")
            ::testing::AddGlobalTestEnvironment(new skip_environment());
        else if (arg == "--fail-global-setup")
            ::testing::AddGlobalTestEnvironment(new fail_environment());
        else if (arg == "--fail-global-teardown")
            ::testing::AddGlobalTestEnvironment(new fail_teardown_environment());
        else if (arg.substr(0, 8) == "--suite=")
        {
            run_all = false;
            suite_name = arg.substr(8);
        }
        else if (arg.substr(0, 9) == "--suites=")
        {
            run_all = false;
            std::stringstream list(arg.substr(9));
            for (std::string name; std::getline(list, name, ',');)
                suite_names.push_back(name);
        }
        else if (arg.substr(0, 7) == "--test=")
        {
            run_all = false;
            std::string full_test = arg.substr(7);

            std::size_t dot_pos = full_test.find('.');
            if (dot_pos != std::string::npos)
            {
                suite_name = full_test.substr(0, dot_pos);
                test_name = full_test.substr(dot_pos + 1);
            }
        }
    }

    if (show_help)
    {
        print_help();
        return 0;
    }

    if (g_throw_in_addition)
    {
        try
        {
            return testcoe::run_test("MathSuite", "Addition");
        }
        catch (const std::runtime_error &error)
        {
            std::printf("Caught: %s\n", error.what());
            return 1;
        }
    }

    if (run_all)
    {
        std::cout << "Running all tests..." << std::endl;
        return testcoe::run();
    }
    else if (!test_name.empty())
    {
        std::cout << "Running test: " << suite_name << "." << test_name << std::endl;
        return testcoe::run_test(suite_name, test_name);
    }
    else if (!suite_names.empty())
    {
        int exit_code = 0;
        for (const std::string &name : suite_names)
        {
            std::cout << "Running suite: " << name << std::endl;
            exit_code = testcoe::run_suite(name);
        }
        return exit_code;
    }
    else if (!suite_name.empty())
    {
        std::cout << "Running suite: " << suite_name << std::endl;
        return testcoe::run_suite(suite_name);
    }

    return testcoe::run();
}
