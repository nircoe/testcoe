#pragma once

#include <gtest/gtest.h>
#include <chrono>
#include <map>
#include <sstream>
#include <streambuf>
#include <string>
#include <string_view>
#include <vector>

namespace testcoe
{
    namespace color
    {
        extern const std::string reset;
        extern const std::string red;
        extern const std::string green;
        extern const std::string yellow;
        extern const std::string cyan;
        extern const std::string bold;
    } // namespace color

    enum class test_status : char
    {
        none = '\0',
        not_run = '.',
        running = 'R',
        passed = 'P',
        failed = 'F',
        skipped = 'S'
    };

    class grid_test_listener : public testing::TestEventListener
    {
        struct test_cell
        {
            const testing::TestInfo *info;
            test_status status;
        };

        testing::TestEventListener *m_original_listener;
        bool m_interactive; // true only on a real TTY, gates per-event grid redraws
        bool m_skipped_as_failed;
        bool m_skipped_in_any_round = false;
        bool m_in_test = false;
        bool m_failed_outside_test = false;

        std::map<std::string, std::vector<test_cell>> m_suites;
        std::map<std::string, std::vector<std::string>> m_failed_test_output;
        std::map<std::string, std::vector<std::string>> m_skipped_test_output;
        std::stringstream m_current_output;
        std::stringstream m_current_skip_output;
        std::string m_current_suite; // empty outside any suite
        int m_total_tests;
        int m_completed_tests;
        int m_passed_tests;
        int m_failed_tests;
        int m_skipped_tests;
        int m_round = 1;
        std::chrono::time_point<std::chrono::high_resolution_clock> m_start_time;

        std::streambuf *m_original_cout_buf;
        std::streambuf *m_original_cerr_buf;
        std::stringstream m_null_stream;

        void print_grid();
        void hide_output();
        void show_output();
        void redraw_grid();
        void set_status(const testing::TestInfo &test_info, test_status status);
        [[nodiscard]] std::string label_with_round(std::string_view name) const;

    public:
        grid_test_listener(testing::TestEventListener *listener, bool skipped_as_failed);
        ~grid_test_listener() override;

        // The skip counts only cover the last --gtest_repeat round, this covers all of them
        [[nodiscard]] bool skipped_in_any_round() const noexcept { return m_skipped_in_any_round; }

        void OnTestProgramStart(const testing::UnitTest &unit_test) override;
        void OnTestIterationStart(const testing::UnitTest &unit_test, int iteration) override;
        void OnEnvironmentsSetUpStart(const testing::UnitTest &unit_test) override;
        void OnEnvironmentsSetUpEnd(const testing::UnitTest &unit_test) override;
        void OnTestSuiteStart(const testing::TestSuite &test_suite) override;
        void OnTestStart(const testing::TestInfo &test_info) override;
        void OnTestPartResult(const testing::TestPartResult &test_part_result) override;
        void OnTestEnd(const testing::TestInfo &test_info) override;
        void OnTestSuiteEnd(const testing::TestSuite &test_suite) override;
        void OnEnvironmentsTearDownStart(const testing::UnitTest &unit_test) override;
        void OnEnvironmentsTearDownEnd(const testing::UnitTest &unit_test) override;
        void OnTestIterationEnd(const testing::UnitTest &unit_test, int iteration) override;
        void OnTestProgramEnd(const testing::UnitTest &unit_test) override;
    };

    // The returned listener is owned by GoogleTest
    grid_test_listener *install_grid_listener(bool skipped_as_failed);
} // namespace testcoe
