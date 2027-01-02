#include <testcoe.hpp>
#include <testcoe/utils/env.hpp>
#include <testcoe/utils/terminal.hpp>
#include <gtest/gtest.h>
#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>
#ifdef _WIN32
    #include <cstdlib>
#endif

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
        const std::string flag = internal::get_env("TESTCOE_SKIPPED_AS_FAILED").value_or("");
        // "0" counts as off, so CI can turn it off without unsetting it
        return !flag.empty() && flag != "0";
    }

    // Google Test's bools are on unless the value is "0"
    static void apply_bool_variable(const std::string &name, bool &flag)
    {
        const std::optional<std::string> value = internal::get_env("TESTCOE_" + name);
        if (!value) return;

        const std::optional<std::string> gtest_value = internal::get_env("GTEST_" + name);
        if (flag == (gtest_value && *gtest_value != "0")) flag = *value != "0";
    }

    // Google Test already read its GTEST_ variables into the flags. A flag that holds something else was set in code,
    // so it stays.
    static void apply_testcoe_variables()
    {
        if (const auto filter = internal::get_env("TESTCOE_FILTER"))
        {
            const std::string untouched = internal::get_env("GTEST_FILTER")
                                              .or_else([] { return internal::get_env("TESTBRIDGE_TEST_ONLY"); })
                                              .value_or("*");
            if (::testing::GTEST_FLAG(filter) == untouched) ::testing::GTEST_FLAG(filter) = *filter;
        }

        if (const auto output = internal::get_env("TESTCOE_OUTPUT"))
        {
            const auto xml_file = internal::get_env("XML_OUTPUT_FILE");
            const std::string untouched =
                internal::get_env("GTEST_OUTPUT").value_or(xml_file ? "xml:" + *xml_file : "");
            if (::testing::GTEST_FLAG(output) == untouched) ::testing::GTEST_FLAG(output) = *output;
        }

        apply_bool_variable("SHUFFLE", ::testing::GTEST_FLAG(shuffle));
        apply_bool_variable("ALSO_RUN_DISABLED_TESTS", ::testing::GTEST_FLAG(also_run_disabled_tests));

        if (const auto seed = internal::get_env("TESTCOE_RANDOM_SEED"))
        {
            std::int32_t untouched = 0;
            if (const auto gtest_seed = internal::get_env("GTEST_RANDOM_SEED"))
                testing::internal::ParseInt32(testing::Message() << "Environment variable GTEST_RANDOM_SEED",
                                              gtest_seed->c_str(), &untouched);

            std::int32_t value = 0;
            if (testing::internal::ParseInt32(testing::Message() << "Environment variable TESTCOE_RANDOM_SEED",
                                              seed->c_str(), &value) &&
                ::testing::GTEST_FLAG(random_seed) == untouched)
                ::testing::GTEST_FLAG(random_seed) = value;
        }
    }

    static void default_to_threadsafe([[maybe_unused]] const char *program)
    {
#ifndef _WIN32
        // Threadsafe runs the program again with execv(), which doesn't search PATH
        if (!program || !std::string_view(program).contains('/')) return;
#endif
        if (!internal::get_env("GTEST_DEATH_TEST_STYLE") && ::testing::GTEST_FLAG(death_test_style) == "fast")
            ::testing::GTEST_FLAG(death_test_style) = "threadsafe";
    }

#ifdef _WIN32
    // A death test child gets the parent's command line plus a filter and an internal flag. InitGoogleTest() without
    // arguments reads neither, so the child would start children forever. The rest of the line is left out, the parent
    // didn't read it either.
    template <typename Char>
    static void read_death_test_flags(int count,
                                      Char **arguments,
                                      std::basic_string_view<std::type_identity_t<Char>> filter_prefix,
                                      std::basic_string_view<std::type_identity_t<Char>> death_test_prefix)
    {
        Char *filter = nullptr;
        Char *death_test = nullptr;
        for (int i = 1; i < count; ++i)
        {
            const std::basic_string_view<Char> argument = arguments[i];
            if (argument.starts_with(filter_prefix)) filter = arguments[i];
            if (argument.starts_with(death_test_prefix)) death_test = arguments[i];
        }
        if (!death_test) return;

        Char *child_arguments[] = {arguments[0], filter, death_test, nullptr};
        int child_count = 3;
        ::testing::InitGoogleTest(&child_count, child_arguments);
    }
#endif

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

        apply_testcoe_variables();
#ifdef _WIN32
        // A wmain program has no __argv
        if (__wargv)
            read_death_test_flags(__argc, __wargv, L"--gtest_filter=", L"--gtest_internal_run_death_test=");
        else
            read_death_test_flags(__argc, __argv, "--gtest_filter=", "--gtest_internal_run_death_test=");
#endif
        // Does nothing in a child that was just initialized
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

        apply_testcoe_variables();
        default_to_threadsafe(argv[0]);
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
        constexpr std::string_view FILTER_FLAG = "--filter=";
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
                    return std::unexpected(std::format("\"{}\" has a filter pattern, use --filter= for it", argument));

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
            else if (argument.starts_with(FILTER_FLAG))
            {
                if (!options.filter.empty())
                    return std::unexpected(std::format("\"{}\" is a second selection, pass one", argument));

                options.filter = argument.substr(FILTER_FLAG.size());
                if (options.filter.empty()) return std::unexpected(std::format("\"{}\" needs a pattern", argument));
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
                  << "  --filter=PATTERN   Run the tests that match a GTEST_FILTER pattern\n"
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
