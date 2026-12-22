#include <testcoe.hpp>
#include <gtest/gtest.h>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace testcoe
{
    static bool s_initialized = false;
    static bool s_skipped_as_failed = false;
    static bool s_program_started = false;
    static grid_test_listener *s_grid_listener = nullptr;

    // gtest skips the listeners for --gtest_help and --gtest_list_tests, so they never reach filtering
    class program_start_probe : public ::testing::EmptyTestEventListener
    {
        void OnTestProgramStart(const ::testing::UnitTest &) override { s_program_started = true; }
    };

    static bool read_skipped_as_failed()
    {
#ifdef _MSC_VER
        // MSVC flags std::getenv as unsafe (C4996), an error under /WX. MinGW may lack _dupenv_s.
        char *value = nullptr;
        std::size_t length = 0;
        if (_dupenv_s(&value, &length, "TESTCOE_SKIPPED_AS_FAILED") != 0 || !value) return false;
        std::string flag = value;
        std::free(value);
#else
        const char *value = std::getenv("TESTCOE_SKIPPED_AS_FAILED");
        if (!value) return false;
        std::string flag = value;
#endif
        // "0" counts as off, so CI can turn it off without unsetting it
        return !flag.empty() && flag != "0";
    }

    static void init_helper()
    {
        if (!testing::GTEST_FLAG(internal_run_death_test).empty())
        {
            s_initialized = true;
            return;
        }

        s_skipped_as_failed = read_skipped_as_failed();
        s_grid_listener = install_grid_listener(s_skipped_as_failed);
        ::testing::UnitTest::GetInstance()->listeners().Append(new program_start_probe);
        install_signal_handlers();

        s_initialized = true;
    }

    void init()
    {
        if (s_initialized) return;

        ::testing::InitGoogleTest();

        init_helper();
    }

    void init(int *argc, char **argv)
    {
        if (s_initialized) return;

        if (!argc || !argv) throw std::invalid_argument("Invalid arguments passed to testcoe::init");

        ::testing::InitGoogleTest(argc, argv);

        init_helper();
    }

    static int run_all_tests()
    {
        s_program_started = false;
        int result = RUN_ALL_TESTS();
        const ::testing::UnitTest *unit_test = ::testing::UnitTest::GetInstance();

        // gtest returns 0 when nothing is selected, so a stale suite or test name would stay green
        if (result == 0 && s_program_started && unit_test->test_to_run_count() == 0)
        {
            const std::string &filter = ::testing::GTEST_FLAG(filter);
            if (filter == "*")
                std::cerr << "No tests to run (none registered, all disabled, or an empty shard)" << std::endl;
            else
                std::cerr << "No tests match the filter \"" << filter << "\"" << std::endl;
            return 1;
        }

        if (result != 0 || !s_skipped_as_failed) return result;

        // A GTEST_SKIP() in a global environment runs no test, so skipped_test_count() stays 0
        if (s_grid_listener->skipped_in_any_round() || unit_test->ad_hoc_test_result().Skipped()) return 1;

        return result;
    }

    bool is_initialized()
    {
        return s_initialized;
    }

    int run()
    {
        if (!s_initialized) throw std::runtime_error("testcoe is not initialized");

        return run_all_tests();
    }

    int run(const std::string &test_filter)
    {
        if (!s_initialized) throw std::runtime_error("testcoe is not initialized");

        if (test_filter.empty()) throw std::invalid_argument("Empty test filter passed to testcoe::run");

        ::testing::GTEST_FLAG(filter) = test_filter;
        return run_all_tests();
    }

    int run_suite(const std::string &suite_name)
    {
        if (!s_initialized) throw std::runtime_error("testcoe is not initialized");

        if (suite_name.empty()) throw std::invalid_argument("Empty suite name passed to testcoe::run_suite");

        return run(suite_name + ".*");
    }

    int run_test(const std::string &suite_name, const std::string &test_name)
    {
        if (!s_initialized) throw std::runtime_error("testcoe is not initialized");

        if (suite_name.empty()) throw std::invalid_argument("Empty suite name passed to testcoe::run_test");
        if (test_name.empty()) throw std::invalid_argument("Empty test name passed to testcoe::run_test");

        return run(suite_name + "." + test_name);
    }

} // namespace testcoe
