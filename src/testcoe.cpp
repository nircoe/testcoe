#include <testcoe.hpp>
#include <testcoe/terminal_utils.hpp>
#include <gtest/gtest.h>
#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdlib>
#include <expected>
#include <format>
#include <iostream>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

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

    struct main_options
    {
        std::string filter; // empty runs everything
        int repeat = 0;     // 0 leaves Google Test's own setting
        bool show_help = false;
        bool show_list = false;
    };

    static std::map<std::string, std::string> &suite_descriptions()
    {
        // Other files' statics may call describe_suite() before a file-level map here is built
        static std::map<std::string, std::string> s_descriptions;
        return s_descriptions;
    }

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

    static int report_error(std::string_view reason)
    {
        std::cerr << "Error: " << reason << std::endl;
        return 1;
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

        if (!argc || !argv)
        {
            report_error("Invalid arguments passed to testcoe::init");
            return;
        }

        ::testing::InitGoogleTest(argc, argv);

        init_helper();
    }

    // A test that throws skips the listener's restore, and a user's main() may catch it and still print
    struct stdout_restorer
    {
        ~stdout_restorer() { terminal::show_stdout(); }
    };

    static int run_all_tests()
    {
        const stdout_restorer restorer;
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
        if (!s_initialized) return report_error("testcoe is not initialized");

        return run_all_tests();
    }

    int run(const std::string &test_filter)
    {
        if (!s_initialized) return report_error("testcoe is not initialized");

        if (test_filter.empty()) return report_error("Empty test filter passed to testcoe::run");

        // A threadsafe death test child must run only the test named in the filter Google Test gave it
        if (::testing::GTEST_FLAG(internal_run_death_test).empty()) ::testing::GTEST_FLAG(filter) = test_filter;

        return run_all_tests();
    }

    int run_suite(const std::string &suite_name)
    {
        if (!s_initialized) return report_error("testcoe is not initialized");

        if (suite_name.empty()) return report_error("Empty suite name passed to testcoe::run_suite");

        return run(suite_name + ".*");
    }

    int run_test(const std::string &suite_name, const std::string &test_name)
    {
        if (!s_initialized) return report_error("testcoe is not initialized");

        if (suite_name.empty()) return report_error("Empty suite name passed to testcoe::run_test");
        if (test_name.empty()) return report_error("Empty test name passed to testcoe::run_test");

        return run(suite_name + "." + test_name);
    }

    // Google Test adds this flag when it runs the binary again for a threadsafe death test
    static bool is_death_test_child(int argc, char **argv)
    {
        for (int i = 1; i < argc; ++i)
            if (std::string_view(argv[i]).starts_with("--gtest_internal_run_death_test=")) return true;
        return false;
    }

    [[nodiscard]] static std::expected<main_options, std::string> parse_main_options(int argc, char **argv)
    {
        constexpr std::string_view SUITE_FLAG = "--suite=";
        constexpr std::string_view TEST_FLAG = "--test=";
        constexpr std::string_view REPEAT_FLAG = "--repeat=";

        main_options options;
        const bool death_test_child = is_death_test_child(argc, argv);
        for (int i = 1; i < argc; ++i)
        {
            const std::string_view argument = argv[i];

            if (argument == "--help")
            {
                options.show_help = true;
                return options;
            }

            if (argument == "--list")
            {
                options.show_list = true;
                return options;
            }

            const bool is_suite = argument.starts_with(SUITE_FLAG);
            if (is_suite || argument.starts_with(TEST_FLAG))
            {
                const std::string_view value = argument.substr(is_suite ? SUITE_FLAG.size() : TEST_FLAG.size());

                if (!options.filter.empty())
                    return std::unexpected(std::format("\"{}\" is a second selection, pass one", argument));
                if (value.find_first_of("*?:-") != std::string_view::npos)
                    return std::unexpected(std::format(
                        "\"{}\" has a filter pattern, use the GTEST_FILTER environment variable for it", argument));

                if (is_suite)
                {
                    if (value.empty()) return std::unexpected(std::format("\"{}\" needs a suite name", argument));
                    options.filter = std::format("{}.*", value);
                    continue;
                }

                const std::size_t dot = value.find('.');
                if (dot == std::string_view::npos || dot == 0 || dot + 1 == value.size())
                    return std::unexpected(std::format("\"{}\" needs a value like SUITE.TEST", argument));
                options.filter = value;
            }
            else if (argument.starts_with(REPEAT_FLAG))
            {
                if (options.repeat != 0) return std::unexpected(std::format("\"{}\" is a second --repeat", argument));

                const std::string_view value = argument.substr(REPEAT_FLAG.size());
                const char *end = value.data() + value.size();
                const auto [parsed_end, error] = std::from_chars(value.data(), end, options.repeat);
                if (error != std::errc{} || parsed_end != end || options.repeat < 1)
                    return std::unexpected(std::format("\"{}\" needs a number, 1 or more", argument));
            }
            else if (!death_test_child || !argument.starts_with("--gtest_"))
            {
                return std::unexpected(std::format("unknown argument \"{}\"", argument));
            }
        }
        return options;
    }

    static int report_main_error(const std::string &reason)
    {
        report_error(reason);
        std::cerr << "Run with --help to see the flags" << std::endl;
        return 1;
    }

    static std::string find_suite_description(const ::testing::TestSuite &suite)
    {
        // Google Test names suites Suite, Prefix/Suite, Suite/0 or Prefix/Suite/0. Only typed suites end with an index.
        std::string_view name = suite.name();
        if (suite.type_param()) name = name.substr(0, name.rfind('/'));
        name.remove_prefix(name.rfind('/') + 1);

        const auto it = suite_descriptions().find(std::string(name));
        return it == suite_descriptions().end() ? "" : it->second;
    }

    static void print_main_help(const char *program)
    {
        std::string_view name = program ? program : "tests";
        name.remove_prefix(name.find_last_of("/\\") + 1);

        std::cout << "Usage: " << name << " [flags]\n\n"
                  << "  --help             Show this help\n"
                  << "  --list             List every test\n"
                  << "  --suite=NAME       Run one test suite\n"
                  << "  --test=SUITE.TEST  Run one test\n"
                  << "  --repeat=N         Run the tests N times\n\n"
                  << "Test suites:\n";

        const ::testing::UnitTest *unit_test = ::testing::UnitTest::GetInstance();
        std::vector<const ::testing::TestSuite *> suites;
        std::size_t width = 0;
        for (int i = 0; i < unit_test->total_test_suite_count(); ++i)
        {
            suites.push_back(unit_test->GetTestSuite(i));
            width = std::max(width, std::string_view(suites.back()->name()).size());
        }

        for (const ::testing::TestSuite *suite : suites)
        {
            const std::string description = find_suite_description(*suite);
            if (description.empty())
                std::cout << "  " << suite->name() << "\n";
            else
                std::cout << std::format("  {:<{}}  {}\n", suite->name(), width, description);
        }
        std::cout << std::flush;
    }

    static void print_test_list()
    {
        const ::testing::UnitTest *unit_test = ::testing::UnitTest::GetInstance();
        for (int i = 0; i < unit_test->total_test_suite_count(); ++i)
        {
            const ::testing::TestSuite *suite = unit_test->GetTestSuite(i);
            for (int j = 0; j < suite->total_test_count(); ++j)
                std::cout << suite->name() << "." << suite->GetTestInfo(j)->name() << "\n";
        }
        std::cout << std::flush;
    }

    int run_main(int argc, char **argv)
    {
        if (s_initialized) return report_main_error("testcoe is already initialized");

        if (!argv) return report_main_error("Invalid arguments passed to testcoe::run_main");

        const auto options = parse_main_options(argc, argv);
        if (!options) return report_main_error(options.error());

        if (options->show_help || options->show_list)
        {
            // Registers the TEST_P tests. Passing the arguments would print Google Test's own help.
            ::testing::InitGoogleTest();
            if (options->show_help)
                print_main_help(argv[0]);
            else
                print_test_list();
            return 0;
        }

        init(&argc, argv);

        if (options->repeat != 0) ::testing::GTEST_FLAG(repeat) = options->repeat;

        return options->filter.empty() ? run() : run(options->filter);
    }

    bool describe_suite(std::string suite_name, std::string description)
    {
        suite_descriptions().insert_or_assign(std::move(suite_name), std::move(description));
        return true;
    }

} // namespace testcoe
