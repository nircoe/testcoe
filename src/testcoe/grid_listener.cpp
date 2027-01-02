#include <testcoe/grid_listener.hpp>
#include <testcoe/signal_handler.hpp>
#include <testcoe/test_hooks.hpp>
#include <testcoe/utils/terminal.hpp>
#include <algorithm>
#include <cstddef>
#include <format>
#include <iomanip>
#include <iostream>
#include <string_view>
#include <utility>

namespace testcoe
{
    namespace color
    {
        static const bool ansi_supported = terminal::is_ansi_enabled();

        const std::string reset = ansi_supported ? "\033[0m" : "";
        const std::string red = ansi_supported ? "\033[31m" : "";
        const std::string green = ansi_supported ? "\033[32m" : "";
        const std::string yellow = ansi_supported ? "\033[33m" : "";
        const std::string cyan = ansi_supported ? "\033[36m" : "";
        const std::string bold = ansi_supported ? "\033[1m" : "";
    } // namespace color

    // Has spaces, so no test suite can have the same name
    static const std::string GLOBAL_SECTION = "Global environment";

    void grid_test_listener::print_grid()
    {
        testcoe::terminal::clear();
        std::cout << color::bold << "Running " << m_total_tests << " tests... "
                  << "Completed: " << m_completed_tests << "/" << m_total_tests << " (P: " << m_passed_tests
                  << ", F: " << m_failed_tests << ", S: " << m_skipped_tests << ")" << color::reset << "\n";

        std::cout << color::green << "P" << color::reset << " - Passed, " << color::red << "F" << color::reset
                  << " - Failed, " << color::cyan << "S" << color::reset << " - Skipped, " << color::yellow << "R"
                  << color::reset << " - Running, "
                  << ". - Not run yet\n\n";

        std::size_t max_name_length = 0;
        if (!m_suites.empty())
        {
            max_name_length = std::max_element(m_suites.begin(), m_suites.end(), [](const auto &a, const auto &b)
                                               { return a.first.length() < b.first.length(); })
                                  ->first.length();
        }

        for (const auto &suite : m_suites)
        {
            std::string suite_name = suite.first;
            const auto &cells = suite.second;

            std::cout << std::setw(max_name_length) << std::left << suite_name << " ";

            int completed_from_suite = 0;
            for (const auto &cell : cells)
            {
                const test_status status = cell.status;
                if (status == test_status::passed || status == test_status::failed || status == test_status::skipped)
                    ++completed_from_suite;

                std::string color;
                switch (status)
                {
                    case test_status::not_run:
                        color = color::reset;
                        break;
                    case test_status::running:
                        color = color::yellow;
                        break;
                    case test_status::passed:
                        color = color::green;
                        break;
                    case test_status::failed:
                        color = color::red;
                        break;
                    case test_status::skipped:
                        color = color::cyan;
                        break;
                    default:
                        break;
                }

                std::cout << color << static_cast<char>(status) << color::reset;
            }

            std::cout << " (" << completed_from_suite << "/" << cells.size() << ")" << std::endl;
        }
    }

    void grid_test_listener::hide_output()
    {
        // Before the swap, so what cout still holds reaches the real stdout
        terminal::hide_stdout();
        std::cout.rdbuf(m_null_stream.rdbuf());
    }

    void grid_test_listener::show_output()
    {
        // Call before drawing, this can change the stdout handle that clear() uses on Windows
        terminal::show_stdout();
        std::cout.rdbuf(m_original_cout_buf);
    }

    void grid_test_listener::redraw_grid()
    {
        show_output();
        print_grid();
        hide_output();
    }

    void grid_test_listener::set_status(const testing::TestInfo &test_info, test_status status)
    {
        const auto suite = m_suites.find(test_info.test_suite_name());
        if (suite == m_suites.end()) return;

        // Found by test, not by run order, since --gtest_shuffle changes the order
        const auto cell = std::ranges::find(suite->second, &test_info, &test_cell::info);
        if (cell != suite->second.end()) cell->status = status;
    }

    std::string grid_test_listener::label_with_round(std::string_view name) const
    {
        return GTEST_FLAG_GET(repeat) != 1 ? std::format("{} (round {})", name, m_round) : std::string(name);
    }

    grid_test_listener::grid_test_listener(testing::TestEventListener *listener, bool skipped_as_failed)
        : m_original_listener(listener), m_interactive(terminal::is_interactive()),
          m_skipped_as_failed(skipped_as_failed), m_total_tests(0), m_completed_tests(0), m_passed_tests(0),
          m_failed_tests(0), m_skipped_tests(0), m_original_cout_buf(std::cout.rdbuf()),
          m_original_cerr_buf(std::cerr.rdbuf())
    {
        g_original_cout_buf = m_original_cout_buf;
        g_original_cerr_buf = m_original_cerr_buf;
    }

    grid_test_listener::~grid_test_listener()
    {
        show_output();
        std::cerr.rdbuf(m_original_cerr_buf);
        delete m_original_listener;
    }

    void grid_test_listener::OnTestProgramStart(const testing::UnitTest &unit_test)
    {
        show_output();

        // Outlives --gtest_repeat rounds, but not the run
        m_skipped_in_any_round = false;
        m_start_time = std::chrono::high_resolution_clock::now();

        // A second run must not show the tests or counts of the first one
        m_suites.clear();
        m_completed_tests = 0;
        m_passed_tests = 0;
        m_failed_tests = 0;
        m_skipped_tests = 0;

        m_total_tests = unit_test.test_to_run_count();
        for (int i = 0; i < unit_test.total_test_suite_count(); ++i)
        {
            const testing::TestSuite *test_suite = unit_test.GetTestSuite(i);
            std::vector<test_cell> cells;

            for (int j = 0; j < test_suite->total_test_count(); ++j)
            {
                const testing::TestInfo *test_info = test_suite->GetTestInfo(j);
                if (test_info->should_run()) cells.push_back({test_info, test_status::not_run});
            }

            if (!cells.empty()) m_suites[test_suite->name()] = std::move(cells);
        }

        std::cout << color::bold << "Running " << m_total_tests << " tests..." << std::endl << color::reset;

        if (m_interactive) print_grid();

        hide_output();
        std::cerr.rdbuf(m_null_stream.rdbuf());
    }

    void grid_test_listener::OnTestIterationStart(const testing::UnitTest &, int iteration)
    {
        m_round = iteration + 1;
        m_completed_tests = 0;
        m_passed_tests = 0;
        m_failed_tests = 0;
        m_skipped_tests = 0;

        for (auto &[suite_name, cells] : m_suites)
            for (auto &cell : cells)
                cell.status = test_status::not_run;

        m_skipped_test_output.clear();
        // Nothing reads the captured output, drop it so long repeat runs don't keep growing
        m_null_stream.str("");
    }

    void grid_test_listener::OnEnvironmentsSetUpStart(const testing::UnitTest &) { }

    void grid_test_listener::OnEnvironmentsSetUpEnd(const testing::UnitTest &) { }

    void grid_test_listener::OnTestSuiteStart(const testing::TestSuite &test_suite)
    {
        m_current_suite = test_suite.name();
    }

    void grid_test_listener::OnTestStart(const testing::TestInfo &test_info)
    {
        m_current_output.str("");
        m_current_output.clear();
        m_current_skip_output.str("");
        m_current_skip_output.clear();
        m_in_test = true;

        set_status(test_info, test_status::running);

        if (m_interactive) redraw_grid();
    }

    // GoogleTest holds its mutex here, so calling current_test_info() or current_test_suite() would deadlock
    void grid_test_listener::OnTestPartResult(const testing::TestPartResult &test_part_result)
    {
        // A thrown exception has no file name or line, and streaming a null file name breaks the stream
        const char *file_name = test_part_result.file_name() ? test_part_result.file_name() : "unknown file";
        const std::string location = test_part_result.line_number() < 0
                                         ? std::string(file_name)
                                         : std::format("{}: {}", file_name, test_part_result.line_number());

        if (test_part_result.failed())
        {
            const std::string text = std::format("{}: Failure\n{}\n", location, test_part_result.summary());

            if (m_in_test)
            {
                m_current_output << text;
                return;
            }

            m_failed_outside_test = true;
            const std::string &section = m_current_suite.empty() ? GLOBAL_SECTION : m_current_suite;
            m_failed_test_output[section].push_back(label_with_round("Setup or teardown") + ":\n" + text);
        }
        else if (test_part_result.skipped())
        {
            const std::string text = std::format("{}: Skipped\n{}\n", location, test_part_result.message());

            if (m_in_test)
            {
                m_current_skip_output << text;
                return;
            }

            const std::string &section = m_current_suite.empty() ? GLOBAL_SECTION : m_current_suite;
            m_skipped_test_output[section].push_back("Setup or teardown:\n" + text);
        }
    }

    void grid_test_listener::OnTestEnd(const testing::TestInfo &test_info)
    {
        const testing::TestResult *result = test_info.result();
        const testing::UnitTest *unit_test = testing::UnitTest::GetInstance();
        // GoogleTest skips every test of a suite whose SetUpTestSuite() failed, and every test when a global
        // environment SetUp() failed fatally. Those are failures, not skips.
        // The unit test result is never cleared, so a non-fatal failure there says nothing about this test
        const bool setup_failed = result->Skipped() && (unit_test->ad_hoc_test_result().HasFatalFailure() ||
                                                        unit_test->current_test_suite()->ad_hoc_test_result().Failed());
        test_status status = test_status::passed;
        // A test can fail an EXPECT_* and then skip itself. The failure wins, like in GoogleTest's exit code.
        if (result->Failed() || setup_failed)
        {
            status = test_status::failed;
            ++m_failed_tests;
            const std::string output = result->Failed() ? m_current_output.str() : "Not run, test setup failed\n";
            m_failed_test_output[test_info.test_suite_name()].push_back(label_with_round(test_info.name()) + ":\n" +
                                                                        output);
        }
        else if (result->Skipped())
        {
            status = test_status::skipped;
            ++m_skipped_tests;
            m_skipped_in_any_round = true;
            m_skipped_test_output[test_info.test_suite_name()].push_back(std::string(test_info.name()) + ":\n" +
                                                                         m_current_skip_output.str());
        }
        else
            ++m_passed_tests;

        set_status(test_info, status);
        m_in_test = false;

        ++m_completed_tests;

        if (m_interactive) redraw_grid();
    }

    void grid_test_listener::OnTestSuiteEnd(const testing::TestSuite &)
    {
        m_current_suite.clear();
    }

    void grid_test_listener::OnEnvironmentsTearDownStart(const testing::UnitTest &) { }

    void grid_test_listener::OnEnvironmentsTearDownEnd(const testing::UnitTest &) { }

    void grid_test_listener::OnTestIterationEnd(const testing::UnitTest &, int) { }

    // Title is 13 characters wide to stay centered in the banner
    static void print_section(const std::string &title_color,
                              const std::string &title,
                              const std::map<std::string, std::vector<std::string>> &outputs)
    {
        std::cout << std::endl
                  << color::bold << title_color << "=========================================" << std::endl
                  << "              " << title << "              " << std::endl
                  << "=========================================" << color::reset << std::endl;

        for (const auto &suite : outputs)
        {
            const std::string_view prefix = suite.first == GLOBAL_SECTION ? "" : "Test Suite: ";
            std::cout << color::bold << prefix << suite.first << color::reset << std::endl;
            for (const auto &test : suite.second)
                std::cout << "  " << test << std::endl;
        }
    }

    void grid_test_listener::OnTestProgramEnd(const testing::UnitTest &unit_test)
    {
        show_output();
        std::cerr.rdbuf(m_original_cerr_buf);

        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::seconds>(end_time - m_start_time);
        auto seconds = duration.count();
        if (auto hook = internal::hook_value("elapsed_seconds")) seconds = *hook;

        std::stringstream time_elapsed;
        if (seconds >= 3600)
            time_elapsed << (seconds / 3600) << " hours, " << ((seconds % 3600) / 60) << " minutes and "
                         << (seconds % 60) << " seconds";
        else if (seconds >= 60)
            time_elapsed << (seconds / 60) << " minutes and " << (seconds % 60) << " seconds";
        else
            time_elapsed << seconds << " seconds";

        // A global environment that skips runs no test at all
        const bool none_ran = m_completed_tests == 0 && unit_test.ad_hoc_test_result().Skipped();
        if (none_ran)
        {
            for (auto &[suite_name, cells] : m_suites)
                for (auto &cell : cells)
                    cell.status = test_status::skipped;
            m_skipped_tests = m_total_tests;
        }

        print_grid();

        std::cout << std::endl
                  << color::bold << "=========================================" << std::endl
                  << "              Test  Summary              " << std::endl
                  << "=========================================" << color::reset << std::endl
                  << "Total Tests: " << m_total_tests << std::endl
                  << "Passed Tests: " << color::green << m_passed_tests << color::reset << std::endl
                  << "Failed Tests: " << (m_failed_tests > 0 ? color::red : color::green) << m_failed_tests
                  << color::reset << std::endl
                  << "Skipped Tests: " << (m_skipped_tests > 0 ? color::cyan : color::green) << m_skipped_tests
                  << color::reset << std::endl
                  << "Time Elapsed: " << time_elapsed.str() << std::endl;

        if (!m_skipped_test_output.empty()) print_section(color::cyan, "Skipped Tests", m_skipped_test_output);

        // The counts cover the last round only, this also holds failures from earlier rounds
        if (!m_failed_test_output.empty()) print_section(color::red, "Failed  Tests", m_failed_test_output);

        if (m_failed_tests > 0)
        {
            std::cout << std::endl
                      << color::bold << color::red << m_failed_tests << " TESTS FAILED. See details above."
                      << color::reset << std::endl;
        }
        // The ad hoc result also holds failures from an earlier run of this process
        else if (m_failed_outside_test || unit_test.ad_hoc_test_result().Failed())
        {
            std::cout << std::endl
                      << color::bold << color::red << "SETUP OR TEARDOWN FAILED, RUN FAILED." << color::reset
                      << std::endl;
        }
        else if (!m_failed_test_output.empty())
        {
            std::cout << std::endl
                      << color::bold << color::red << "TESTS FAILED IN AN EARLIER ROUND, RUN FAILED." << color::reset
                      << std::endl;
        }
        else if (unit_test.test_to_run_count() == 0)
        {
            std::cout << std::endl
                      << color::bold << color::red << "NO TESTS RAN. RUN FAILED." << color::reset << std::endl;
        }
        else if (m_skipped_as_failed && (m_skipped_in_any_round || unit_test.ad_hoc_test_result().Skipped()))
        {
            std::cout << std::endl
                      << color::bold << color::red << "TESTS SKIPPED AND TESTCOE_SKIPPED_AS_FAILED IS SET, RUN FAILED."
                      << color::reset << std::endl;
        }
        else if (m_skipped_tests > 0)
        {
            std::cout << std::endl
                      << color::bold << color::cyan << m_skipped_tests << (m_skipped_tests == 1 ? " TEST" : " TESTS")
                      << " SKIPPED. " << (none_ran ? "NONE RAN." : "ALL THE REST PASSED!") << color::reset << std::endl;
        }
        else
        {
            std::cout << std::endl << color::bold << color::green << "ALL TESTS PASSED!" << color::reset << std::endl;
        }

        // Cleared here and not on start, a failure raised before RUN_ALL_TESTS() has to stay
        m_failed_test_output.clear();
        m_failed_outside_test = false;
        m_round = 1;
    }

    grid_test_listener *install_grid_listener(bool skipped_as_failed)
    {
        auto &listeners = ::testing::UnitTest::GetInstance()->listeners();
        auto default_listener = listeners.Release(listeners.default_result_printer());

        auto *grid_listener = new grid_test_listener(default_listener, skipped_as_failed);
        listeners.Append(grid_listener);
        return grid_listener;
    }
} // namespace testcoe
