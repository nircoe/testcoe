#include <testcoe.hpp>
#include <gtest/gtest.h>
#include <cstddef>
#include <iostream>
#include <string>

extern bool g_fail_suite_setup;
extern bool g_fail_first_round;
extern bool g_skip_first_round;
extern bool g_slow_first_round;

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

void print_help()
{
    std::cout << "Usage: ./filter_example [options]" << std::endl;
    std::cout << "Options:" << std::endl;
    std::cout << "  --help           Display this help message" << std::endl;
    std::cout << "  --all            Run all tests (default)" << std::endl;
    std::cout << "  --suite=NAME     Run only the specified test suite" << std::endl;
    std::cout << "  --test=SUITE.TEST Run only the specified test" << std::endl;
    std::cout << "  --fail-first-round Make MathSuite.Addition fail on its first run only" << std::endl;
    std::cout << "  --skip-first-round Make MathSuite.Subtraction skip on its first run only" << std::endl;
    std::cout << "  --slow-first-round Make MathSuite.Multiplication slow on its first run only" << std::endl;
    std::cout << "  --run-twice      With --suite, run the suite two times in one process" << std::endl;
    std::cout << "  --fail-suite-setup Make SetupSuite's SetUpTestSuite() fail" << std::endl;
    std::cout << "  --skip-global-setup Skip every test from a global environment" << std::endl;
    std::cout << "  --fail-global-setup Make a global environment's SetUp() fail" << std::endl;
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

    testcoe::init(&argc, argv);

    bool show_help = false;
    bool run_all = true;
    bool run_twice = false;
    std::string suite_name;
    std::string test_name;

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
        else if (arg == "--run-twice")
            run_twice = true;
        else if (arg == "--fail-suite-setup")
            g_fail_suite_setup = true;
        else if (arg == "--skip-global-setup")
            ::testing::AddGlobalTestEnvironment(new skip_environment());
        else if (arg == "--fail-global-setup")
            ::testing::AddGlobalTestEnvironment(new fail_environment());
        else if (arg.substr(0, 8) == "--suite=")
        {
            run_all = false;
            suite_name = arg.substr(8);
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
    else if (!suite_name.empty())
    {
        std::cout << "Running suite: " << suite_name << std::endl;
        if (run_twice) testcoe::run_suite(suite_name);
        return testcoe::run_suite(suite_name);
    }

    return testcoe::run();
}
