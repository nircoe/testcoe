#include <testcoe/grid_listener.hpp>
#include <testcoe/signal_handler.hpp>
#include <testcoe/terminal_utils.hpp>
#include <testcoe/test_hooks.hpp>
#include <algorithm>
#include <format>
#include <iomanip>
#include <iostream>
#include <stdexcept>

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
        if (!m_suite_test_status.empty())
        {
            max_name_length =
                std::max_element(m_suite_test_status.begin(), m_suite_test_status.end(),
                                 [](const auto &a, const auto &b) { return a.first.length() < b.first.length(); })
                    ->first.length();
        }

        for (const auto &suite : m_suite_test_status)
        {
            std::string suite_name = suite.first;
            const auto &statuses = suite.second;

            std::cout << std::setw(max_name_length) << std::left << suite_name << " ";

            int completed_from_suite = 0;
            for (const auto &status : statuses)
            {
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

            std::cout << " (" << completed_from_suite << "/" << statuses.size() << ")" << std::endl;
        }
    }

    grid_test_listener::grid_test_listener(testing::TestEventListener *listener, bool skipped_as_failed)
        : m_original_listener(listener), m_interactive(terminal::is_interactive()),
          m_skipped_as_failed(skipped_as_failed), m_total_tests(0), m_completed_tests(0), m_passed_tests(0),
          m_failed_tests(0), m_skipped_tests(0), m_original_cout_buf(std::cout.rdbuf()),
          m_original_cerr_buf(std::cerr.rdbuf())
    {
        if (!listener) throw std::invalid_argument("Null listener passed to grid_test_listener constructor");

        m_start_time = std::chrono::high_resolution_clock::now();
        g_original_cout_buf = m_original_cout_buf;
        g_original_cerr_buf = m_original_cerr_buf;
    }

    grid_test_listener::~grid_test_listener()
    {
        std::cout.rdbuf(m_original_cout_buf);
        std::cerr.rdbuf(m_original_cerr_buf);
        delete m_original_listener;
    }

    void grid_test_listener::OnTestProgramStart(const testing::UnitTest &unit_test)
    {
        std::cout.rdbuf(m_original_cout_buf);

        // These outlive --gtest_repeat rounds, but not the run
        m_failed_test_output.clear();
        m_skipped_in_any_round = false;

        m_total_tests = unit_test.total_test_count();
        for (int i = 0; i < unit_test.total_test_suite_count(); ++i)
        {
            const testing::TestSuite *test_suite = unit_test.GetTestSuite(i);
            std::string suite_name = test_suite->name();

            m_suite_test_status[suite_name] =
                std::vector<test_status>(test_suite->total_test_count(), test_status::not_run);
            m_suite_test_names[suite_name] = std::vector<std::string>(test_suite->total_test_count());
            m_current_test_index[suite_name] = 0;

            for (int j = 0; j < test_suite->total_test_count(); ++j)
            {
                const testing::TestInfo *test_info = test_suite->GetTestInfo(j);
                m_suite_test_names[suite_name][j] = test_info->name();
            }
        }

        std::cout << color::bold << "Running " << m_total_tests << " tests..." << std::endl << color::reset;

        if (m_interactive) print_grid();

        std::cout.rdbuf(m_null_stream.rdbuf());
        std::cerr.rdbuf(m_null_stream.rdbuf());
    }

    void grid_test_listener::OnTestIterationStart(const testing::UnitTest &, int iteration)
    {
        m_round = iteration + 1;
        m_completed_tests = 0;
        m_passed_tests = 0;
        m_failed_tests = 0;
        m_skipped_tests = 0;

        for (auto &[suite_name, index] : m_current_test_index)
            index = 0;
        for (auto &[suite_name, statuses] : m_suite_test_status)
            std::fill(statuses.begin(), statuses.end(), test_status::not_run);

        m_skipped_test_output.clear();
        // Nothing reads the captured output, drop it so long repeat runs don't keep growing
        m_null_stream.str("");
    }

    void grid_test_listener::OnEnvironmentsSetUpStart(const testing::UnitTest &) { }

    void grid_test_listener::OnEnvironmentsSetUpEnd(const testing::UnitTest &) { }

    void grid_test_listener::OnTestSuiteStart(const testing::TestSuite &test_suite)
    {
        m_current_test_suite = test_suite.name();

        if (m_suite_test_status.find(m_current_test_suite) == m_suite_test_status.end())
        {
            m_suite_test_status[m_current_test_suite] = std::vector<test_status>();
            m_suite_test_names[m_current_test_suite] = std::vector<std::string>();
            m_current_test_index[m_current_test_suite] = 0;
        }
    }

    void grid_test_listener::OnTestStart(const testing::TestInfo &test_info)
    {
        if (m_current_test_suite.empty() || m_suite_test_status.find(m_current_test_suite) == m_suite_test_status.end())
            return;

        m_current_test = test_info.name();
        m_current_output.str("");
        m_current_output.clear();
        m_current_skip_output.str("");
        m_current_skip_output.clear();

        int test_index = m_current_test_index[m_current_test_suite];
        if (0 <= test_index && test_index < static_cast<int>(m_suite_test_status[m_current_test_suite].size()))
            m_suite_test_status[m_current_test_suite][test_index] = test_status::running;

        if (m_interactive)
        {
            std::cout.rdbuf(m_original_cout_buf);
            print_grid();
            std::cout.rdbuf(m_null_stream.rdbuf());
        }
    }

    void grid_test_listener::OnTestPartResult(const testing::TestPartResult &test_part_result)
    {
        if (test_part_result.failed())
            m_current_output << test_part_result.file_name() << ": " << test_part_result.line_number() << ": Failure"
                             << std::endl
                             << test_part_result.summary() << std::endl;
        else if (test_part_result.skipped())
            m_current_skip_output << test_part_result.file_name() << ": " << test_part_result.line_number()
                                  << ": Skipped" << std::endl
                                  << test_part_result.message() << std::endl;
    }

    void grid_test_listener::OnTestEnd(const testing::TestInfo &test_info)
    {
        int test_index = m_current_test_index[m_current_test_suite]++;

        const testing::TestResult *result = test_info.result();
        const testing::UnitTest *unit_test = testing::UnitTest::GetInstance();
        // GoogleTest skips every test of a suite whose SetUpTestSuite() failed, and every test when a global
        // environment SetUp() failed fatally. Those are failures, not skips.
        const bool setup_failed = result->Skipped() && (unit_test->ad_hoc_test_result().Failed() ||
                                                        unit_test->current_test_suite()->ad_hoc_test_result().Failed());
        test_status status = test_status::passed;
        // A test can fail an EXPECT_* and then skip itself. The failure wins, like in GoogleTest's exit code.
        if (result->Failed() || setup_failed)
        {
            status = test_status::failed;
            ++m_failed_tests;
            const std::string output = result->Failed() ? m_current_output.str() : "Not run, test setup failed\n";
            const std::string label =
                GTEST_FLAG_GET(repeat) != 1 ? std::format("{} (round {})", m_current_test, m_round) : m_current_test;
            m_failed_test_output[m_current_test_suite].push_back(label + ":\n" + output);
        }
        else if (result->Skipped())
        {
            status = test_status::skipped;
            ++m_skipped_tests;
            m_skipped_in_any_round = true;
            m_skipped_test_output[m_current_test_suite].push_back(m_current_test + ":\n" + m_current_skip_output.str());
        }
        else
            ++m_passed_tests;

        if (0 <= test_index && test_index < static_cast<int>(m_suite_test_status[m_current_test_suite].size()))
            m_suite_test_status[m_current_test_suite][test_index] = status;

        ++m_completed_tests;

        if (m_interactive)
        {
            std::cout.rdbuf(m_original_cout_buf);
            print_grid();
            std::cout.rdbuf(m_null_stream.rdbuf());
        }
    }

    void grid_test_listener::OnTestSuiteEnd(const testing::TestSuite &) { }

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
            std::cout << color::bold << "Test Suite: " << suite.first << color::reset << std::endl;
            for (const auto &test : suite.second)
                std::cout << "  " << test << std::endl;
        }
    }

    void grid_test_listener::OnTestProgramEnd(const testing::UnitTest &unit_test)
    {
        std::cout.rdbuf(m_original_cout_buf);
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

        if (m_skipped_tests > 0) print_section(color::cyan, "Skipped Tests", m_skipped_test_output);

        // The counts cover the last round only, this also holds failures from earlier rounds
        if (!m_failed_test_output.empty()) print_section(color::red, "Failed  Tests", m_failed_test_output);

        if (m_failed_tests > 0)
        {
            std::cout << std::endl
                      << color::bold << color::red << m_failed_tests << " TESTS FAILED. See details above."
                      << color::reset << std::endl;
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
                      << " SKIPPED. ALL THE REST PASSED!" << color::reset << std::endl;
        }
        else
        {
            std::cout << std::endl << color::bold << color::green << "ALL TESTS PASSED!" << color::reset << std::endl;
        }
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
