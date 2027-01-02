#include <gtest/gtest.h>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef _WIN32
    #include <io.h>
    #include <process.h>
#else
    #include <poll.h>
    #include <sys/wait.h>
    #include <unistd.h>
    #ifdef __APPLE__
        #include <util.h>
    #else
        #include <pty.h>
    #endif
#endif

// Sets an env var for one test and always removes it on exit, so an early ASSERT_* return can't leak it into
// later tests. An empty value removes it, unless keep_empty is set. Windows always removes it. Examples started by
// run_command() inherit it.
class scoped_env_var
{
    std::string m_name;

    static void set(const std::string &name, const std::string &value, [[maybe_unused]] bool keep_empty = false)
    {
#ifdef _WIN32
        _putenv_s(name.c_str(), value.c_str());
#else
        if (value.empty() && !keep_empty)
            unsetenv(name.c_str());
        else
            setenv(name.c_str(), value.c_str(), 1);
#endif
    }

public:
    scoped_env_var(std::string name, const std::string &value, bool keep_empty = false) : m_name(std::move(name))
    {
        set(m_name, value, keep_empty);
    }
    scoped_env_var(const scoped_env_var &) = delete;
    scoped_env_var &operator=(const scoped_env_var &) = delete;
    ~scoped_env_var() { set(m_name, ""); }
};

class ExampleTests : public ::testing::Test
{
    // A developer or CI shell may have these set, and they change what the examples do
    scoped_env_var m_filter{"TESTCOE_FILTER", ""};
    scoped_env_var m_output{"TESTCOE_OUTPUT", ""};
    scoped_env_var m_shuffle{"TESTCOE_SHUFFLE", ""};
    scoped_env_var m_random_seed{"TESTCOE_RANDOM_SEED", ""};
    scoped_env_var m_also_run_disabled{"TESTCOE_ALSO_RUN_DISABLED_TESTS", ""};
    scoped_env_var m_death_test_style{"GTEST_DEATH_TEST_STYLE", ""};

protected:
    std::string run_command(const std::string &command, int *exit_code_out = nullptr)
    {
        std::string result;
        std::string full_command = command;

        full_command += " 2>&1";

#ifdef _WIN32
        FILE *pipe = _popen(full_command.c_str(), "r");
#else
        FILE *pipe = popen(full_command.c_str(), "r");
#endif

        if (!pipe)
        {
            return "ERROR: Failed to run command: " + command;
        }

        char buffer[512];
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr)
        {
            result += buffer;
        }

        int exit_code;
#ifdef _WIN32
        exit_code = _pclose(pipe);
#else
        exit_code = pclose(pipe);
        // On Unix pclose returns the raw wait status
        if (WIFEXITED(exit_code))
        {
            exit_code = WEXITSTATUS(exit_code);
        }
#endif

        if (exit_code_out) *exit_code_out = exit_code;

        return result;
    }

    bool executable_exists(const std::string &path)
    {
#ifdef _WIN32
        return (_access(path.c_str(), 0) == 0);
#else
        return (access(path.c_str(), F_OK) == 0 && access(path.c_str(), X_OK) == 0);
#endif
    }

    // Color codes are printed even through a pipe on Linux and macOS, so they split up the text we look for
    std::string strip_ansi(const std::string &text)
    {
        std::string result;
        for (std::size_t i = 0; i < text.size(); ++i)
        {
            if (text[i] == '\033' && i + 1 < text.size() && text[i + 1] == '[')
            {
                i += 2;
                while (i < text.size() && (text[i] < '@' || text[i] > '~'))
                    ++i;
                continue;
            }
            result += text[i];
        }
        return result;
    }

    void expect_stdout_hidden(const std::string &output)
    {
        for (const char *marker : {"testcoe-printf-marker", "testcoe-std-print-marker"})
            EXPECT_TRUE(output.find(marker) == std::string::npos) << marker << " should be hidden. Output: " << output;
        EXPECT_TRUE(output.find("testcoe-stderr-marker") != std::string::npos) << "Missing stderr. Output: " << output;
        EXPECT_TRUE(output.find("Test  Summary") != std::string::npos) << "Missing summary. Output: " << output;
    }

    std::string get_executable_path(std::string_view example_name)
    {
        if (example_name == "api") return TESTCOE_API_EXAMPLE_PATH;
        if (example_name == "basic") return TESTCOE_BASIC_EXAMPLE_PATH;
        if (example_name == "crash") return TESTCOE_CRASH_EXAMPLE_PATH;
        if (example_name == "default_main") return TESTCOE_DEFAULT_MAIN_EXAMPLE_PATH;
        if (example_name == "filter") return TESTCOE_FILTER_EXAMPLE_PATH;
        return "";
    }

#ifndef _WIN32
    // Runs the example with its stdout on a pseudo terminal, so it takes the interactive path. Reads until the child
    // closes the terminal (EIO on Linux, 0 on macOS) or the timeout hits. A nullptr argument passes no arguments.
    std::string run_on_terminal(const std::string &executable, const char *argument, int &status)
    {
        int master = -1;
        const pid_t child = forkpty(&master, nullptr, nullptr, nullptr);
        if (child == -1)
        {
            ADD_FAILURE() << "forkpty failed";
            return "";
        }

        if (child == 0)
        {
            setenv("TERM", "xterm", 1);
            execl(executable.c_str(), executable.c_str(), argument, static_cast<char *>(nullptr));
            _exit(127);
        }

        std::string output;
        char buffer[512];
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        bool timed_out = false;

        while (true)
        {
            const auto left = deadline - std::chrono::steady_clock::now();
            const auto left_ms = std::chrono::duration_cast<std::chrono::milliseconds>(left).count();
            if (left_ms <= 0)
            {
                timed_out = true;
                break;
            }

            pollfd fd = {master, POLLIN, 0};
            if (poll(&fd, 1, static_cast<int>(left_ms)) <= 0) continue;

            const ssize_t count = read(master, buffer, sizeof(buffer));
            if (count <= 0) break;
            output.append(buffer, static_cast<std::size_t>(count));
        }

        if (timed_out) kill(child, SIGKILL);
        close(master);

        waitpid(child, &status, 0);

        if (timed_out) ADD_FAILURE() << executable << " didn't finish in time. Output: " << output;
        return output;
    }
#endif
};

TEST_F(ExampleTests, BasicExampleRuns)
{
    std::string executable = get_executable_path("basic");
    std::cout << "get_executable_path of \"basic\" returned: " << executable << std::endl;

    ASSERT_TRUE(executable_exists(executable)) << "Basic example executable not found: " << executable;

    std::string output = run_command(executable);

    std::cout << "Basic example output length: " << output.length() << std::endl;
    if (output.find("ERROR:") != std::string::npos)
    {
        std::cout << "Error in output: " << output << std::endl;
    }

    EXPECT_TRUE(output.find("testcoe Basic Example") != std::string::npos) << "Missing header in basic example output";

    EXPECT_TRUE(output.find("Running") != std::string::npos) << "Missing 'Running' text in output";

    EXPECT_TRUE(output.find("MathTest") != std::string::npos) << "Missing MathTest suite in output";

    EXPECT_TRUE(output.find("StringTest") != std::string::npos) << "Missing StringTest suite in output";

    EXPECT_TRUE(output.find("VectorTest") != std::string::npos) << "Missing VectorTest suite in output";

    EXPECT_TRUE(output.find("P - Passed") != std::string::npos || output.find("Passed") != std::string::npos)
        << "Missing grid legend in output";

    EXPECT_TRUE(output.find("Test  Summary") != std::string::npos || output.find("Summary") != std::string::npos)
        << "Missing test summary in output";
}

// run_command() pipes output through popen/_popen, which is never a TTY, so this covers
// the non-interactive path (see terminal::is_interactive()).
TEST_F(ExampleTests, BasicExampleNonInteractiveOutputHasNoDuplicateGridFrames)
{
    std::string executable = get_executable_path("basic");
    ASSERT_TRUE(executable_exists(executable)) << "Basic example executable not found: " << executable;

    std::string output = run_command(executable);

    // Sits between print_grid()'s two dynamic counts, so it's never split by ANSI color codes.
    const std::string grid_frame_marker = " tests... Completed: ";

    std::size_t frame_count = 0;
    std::size_t pos = 0;
    while ((pos = output.find(grid_frame_marker, pos)) != std::string::npos)
    {
        ++frame_count;
        pos += grid_frame_marker.length();
    }

    EXPECT_EQ(frame_count, 1u) << "Non-interactive output should contain exactly one grid frame (the final summary), "
                               << "not one per test start/end event. Output:\n"
                               << output;

    // Loose bound. A duplicate-frame regression would blow well past this.
    std::size_t line_count = 0;
    for (char c : output)
        if (c == '\n') ++line_count;

    EXPECT_LT(line_count, 60u) << "Non-interactive output is unexpectedly long (" << line_count << " lines) - possible "
                               << "duplicate-frame regression. Output:\n"
                               << output;
}

TEST_F(ExampleTests, BasicExampleHidesStdoutPrints)
{
    std::string executable = get_executable_path("basic");
    ASSERT_TRUE(executable_exists(executable)) << "Basic example executable not found: " << executable;

    const std::string output = run_command(executable);

    expect_stdout_hidden(output);
}

TEST_F(ExampleTests, FilterExampleRuns)
{
    std::string executable = get_executable_path("filter");

    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    std::string help_output = run_command(executable + " --help");
    EXPECT_TRUE(help_output.find("Usage:") != std::string::npos) << "Help option not working. Output: " << help_output;

    std::string all_output = run_command(executable + " --all");
    EXPECT_TRUE(all_output.find("Running all tests") != std::string::npos) << "All tests option not working";
    EXPECT_TRUE(all_output.find("MathSuite") != std::string::npos) << "Missing MathSuite in filter example";

    std::string suite_output = run_command(executable + " --suite=MathSuite");
    EXPECT_TRUE(suite_output.find("Running suite: MathSuite") != std::string::npos) << "Suite filtering not working";
    EXPECT_TRUE(suite_output.find("MathSuite") != std::string::npos) << "MathSuite not run when filtered";

    std::string test_output = run_command(executable + " --test=MathSuite.Addition");
    EXPECT_TRUE(test_output.find("Running test: MathSuite.Addition") != std::string::npos)
        << "Test filtering not working";
}

TEST_F(ExampleTests, FilterExampleReportsSkippedTests)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    // A developer or CI shell may have it set
    scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "");

    int exit_code = -1;
    std::string output = strip_ansi(run_command(executable + " --suite=SkipSuite", &exit_code));

    EXPECT_EQ(exit_code, 0) << "A skipped test alone should not fail the run. Output: " << output;
    EXPECT_TRUE(output.find("SkipSuite") != std::string::npos && output.find("S (1/1)") != std::string::npos)
        << "Missing 'S' for SkipSuite in the grid. Output: " << output;
    EXPECT_TRUE(output.find("Skipped Tests: 1") != std::string::npos) << "Missing skipped count. Output: " << output;
    EXPECT_TRUE(output.find("Failed Tests: 0") != std::string::npos)
        << "A skipped test should not count as failed. Output: " << output;
    EXPECT_TRUE(output.find("No device on this machine, skipping") != std::string::npos)
        << "Missing skip message in the skipped section. Output: " << output;
    EXPECT_TRUE(output.find("1 TEST SKIPPED. ALL THE REST PASSED!") != std::string::npos)
        << "Missing skipped verdict line. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleSkippedAsFailedFlag)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "1");

    int exit_code = -1;
    std::string skip_output = strip_ansi(run_command(executable + " --suite=SkipSuite", &exit_code));

    EXPECT_NE(exit_code, 0) << "TESTCOE_SKIPPED_AS_FAILED should fail a run with a skip. Output: " << skip_output;
    EXPECT_TRUE(skip_output.find("Skipped Tests: 1") != std::string::npos)
        << "The flag should not change the skipped display. Output: " << skip_output;
    EXPECT_TRUE(skip_output.find("Failed Tests: 0") != std::string::npos)
        << "The flag should not count the skip as failed. Output: " << skip_output;
    EXPECT_TRUE(skip_output.find("TESTCOE_SKIPPED_AS_FAILED IS SET, RUN FAILED.") != std::string::npos)
        << "The verdict should say the run failed. Output: " << skip_output;
    EXPECT_TRUE(skip_output.find("ALL THE REST PASSED!") == std::string::npos)
        << "The verdict should not say the run passed. Output: " << skip_output;

    std::string math_output = strip_ansi(run_command(executable + " --suite=MathSuite", &exit_code));

    EXPECT_EQ(exit_code, 0) << "TESTCOE_SKIPPED_AS_FAILED should not fail a run without skips. Output: " << math_output;
    EXPECT_TRUE(math_output.find("NO TESTS RAN") == std::string::npos)
        << "A matching suite should not report an empty selection. Output: " << math_output;
    EXPECT_TRUE(math_output.find("ALL TESTS PASSED!") != std::string::npos)
        << "Missing passed verdict line. Output: " << math_output;
}

// "0" and an empty value both turn the flag off, so CI can switch it off without unsetting it
TEST_F(ExampleTests, FilterExampleSkippedAsFailedOffValues)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    int exit_code = -1;

    // Test 1: "0" doesn't fail a run with a skip
    {
        scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "0");

        std::string output = strip_ansi(run_command(executable + " --suite=SkipSuite", &exit_code));

        EXPECT_EQ(exit_code, 0) << "TESTCOE_SKIPPED_AS_FAILED=0 should not fail a run with a skip. Output: " << output;
        EXPECT_TRUE(output.find("1 TEST SKIPPED. ALL THE REST PASSED!") != std::string::npos)
            << "Missing skipped verdict line. Output: " << output;
    }

    // Test 2: an empty value doesn't fail a run with a skip. Windows can't set an empty variable (_putenv_s
    // removes it), so there this block would only repeat the unset case.
#ifndef _WIN32
    {
        scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "", true);

        std::string output = strip_ansi(run_command(executable + " --suite=SkipSuite", &exit_code));

        EXPECT_EQ(exit_code, 0) << "An empty TESTCOE_SKIPPED_AS_FAILED should not fail a run with a skip. Output: "
                                << output;
        EXPECT_TRUE(output.find("1 TEST SKIPPED. ALL THE REST PASSED!") != std::string::npos)
            << "Missing skipped verdict line. Output: " << output;
    }
#endif
}

TEST_F(ExampleTests, FilterExampleReportsManySkippedTests)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "");

    int exit_code = -1;
    std::string output = strip_ansi(run_command(executable + " --suite=SkipManySuite", &exit_code));

    EXPECT_EQ(exit_code, 0) << "Skipped tests alone should not fail the run. Output: " << output;
    EXPECT_TRUE(output.find("Skipped Tests: 2") != std::string::npos) << "Missing skipped count. Output: " << output;
    EXPECT_TRUE(output.find("2 TESTS SKIPPED. ALL THE REST PASSED!") != std::string::npos)
        << "Missing plural skipped verdict line. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleSuiteSetupFailureIsFailed)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "");

    int exit_code = -1;
    std::string pass_output = strip_ansi(run_command(executable + " --suite=SetupSuite", &exit_code));
    EXPECT_EQ(exit_code, 0) << "SetupSuite should pass without --fail-suite-setup. Output: " << pass_output;

    std::string output = strip_ansi(run_command(executable + " --fail-suite-setup --suite=SetupSuite", &exit_code));

    EXPECT_NE(exit_code, 0) << "A failed SetUpTestSuite() should fail the run. Output: " << output;
    EXPECT_TRUE(output.find("Failed Tests: 1") != std::string::npos)
        << "A test skipped by a failed suite setup should count as failed. Output: " << output;
    EXPECT_TRUE(output.find("Skipped Tests: 0") != std::string::npos)
        << "A test skipped by a failed suite setup should not count as skipped. Output: " << output;
    EXPECT_TRUE(output.find("Not run, test setup failed") != std::string::npos)
        << "Missing setup failure note in the failed section. Output: " << output;
    EXPECT_TRUE(output.find("TESTS FAILED") != std::string::npos) << "Missing failed verdict line. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleGlobalSetupFailureIsFailed)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "");

    int exit_code = -1;
    std::string output = strip_ansi(run_command(executable + " --fail-global-setup --suite=MathSuite", &exit_code));

    EXPECT_NE(exit_code, 0) << "A failed global SetUp() should fail the run. Output: " << output;
    EXPECT_TRUE(output.find("Skipped Tests: 0") != std::string::npos)
        << "A test skipped by a failed global setup should not count as skipped. Output: " << output;
    EXPECT_TRUE(output.find("Not run, test setup failed") != std::string::npos)
        << "Missing setup failure note in the failed section. Output: " << output;
    EXPECT_TRUE(output.find("TESTS FAILED") != std::string::npos) << "Missing failed verdict line. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleListsTeardownFailures)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "");

    struct teardown_case
    {
        std::string arguments;
        std::string section;
        std::string message;
    };
    const std::vector<teardown_case> cases = {
        {" --fail-suite-teardown --suite=SetupSuite", "Test Suite: SetupSuite", "Suite teardown failed"},
        {" --fail-global-teardown --suite=MathSuite", "Global environment", "Global teardown failed"}};

    for (const teardown_case &entry : cases)
    {
        int exit_code = -1;
        const std::string output = strip_ansi(run_command(executable + entry.arguments, &exit_code));

        EXPECT_NE(exit_code, 0) << "A failed teardown should fail the run. Output: " << output;
        EXPECT_TRUE(output.find("Failed Tests: 0") != std::string::npos)
            << "A teardown failure is not a failed test. Output: " << output;
        EXPECT_TRUE(output.find(entry.section) != std::string::npos)
            << "Missing " << entry.section << ". Output: " << output;
        EXPECT_TRUE(output.find("Setup or teardown:") != std::string::npos) << "Missing label. Output: " << output;
        EXPECT_TRUE(output.find(entry.message) != std::string::npos) << "Missing message. Output: " << output;
        EXPECT_TRUE(output.find("SETUP OR TEARDOWN FAILED, RUN FAILED.") != std::string::npos)
            << "Missing failed verdict line. Output: " << output;
        EXPECT_TRUE(output.find("ALL TESTS PASSED!") == std::string::npos) << "Wrong verdict. Output: " << output;
        EXPECT_TRUE(output.find("Test Suite: Global environment") == std::string::npos)
            << "The global environment is not a suite. Output: " << output;
    }
}

TEST_F(ExampleTests, FilterExampleRepeatKeepsSkipsAfterTeardownFailure)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;
    const std::string command = executable + " --fail-global-teardown --suite=SkipSuite --gtest_repeat=2"
                                             " --gtest_recreate_environments_when_repeating";

    int exit_code = -1;
    const std::string output = strip_ansi(run_command(command, &exit_code));

    EXPECT_NE(exit_code, 0) << "A failed teardown should fail the run. Output: " << output;
    EXPECT_TRUE(output.find("Skipped Tests: 1") != std::string::npos)
        << "A real skip in the second round should count as skipped. Output: " << output;
    EXPECT_TRUE(output.find("Not run, test setup failed") == std::string::npos)
        << "Nothing failed in a setup. Output: " << output;
    EXPECT_TRUE(output.find("Setup or teardown (round 2):") != std::string::npos)
        << "Missing round label. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleGlobalSkip)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    int exit_code = -1;
    {
        scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "");
        std::string output = strip_ansi(run_command(executable + " --skip-global-setup --suite=MathSuite", &exit_code));
        EXPECT_EQ(exit_code, 0) << "A global skip alone should not fail the run. Output: " << output;
        for (const char *text :
             {"No device on this machine, skipping all tests", "Skipped Tests: 4", "4 TESTS SKIPPED. NONE RAN."})
            EXPECT_TRUE(output.find(text) != std::string::npos) << "Missing " << text << ". Output: " << output;
        EXPECT_TRUE(output.find("ALL TESTS PASSED") == std::string::npos) << "No test ran. Output: " << output;
    }

    scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "1");
    std::string output = strip_ansi(run_command(executable + " --skip-global-setup --suite=MathSuite", &exit_code));

    EXPECT_NE(exit_code, 0) << "TESTCOE_SKIPPED_AS_FAILED should fail a run skipped by a global environment. Output: "
                            << output;
    EXPECT_TRUE(output.find("TESTCOE_SKIPPED_AS_FAILED IS SET, RUN FAILED.") != std::string::npos)
        << "The verdict should say the run failed. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleCaughtThrowKeepsStdout)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    int exit_code = -1;
    const std::string output = strip_ansi(run_command(executable + " --catch-throw", &exit_code));

    EXPECT_EQ(exit_code, 1) << "The example returns 1 after it catches. Output: " << output;
    EXPECT_TRUE(output.find("Caught: Thrown from MathSuite.Addition") != std::string::npos)
        << "What main() prints after the catch should show. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleEmptySelectionFails)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "");

    int exit_code = -1;

    // Test 1: a suite name that matches nothing fails the run
    {
        std::string output = strip_ansi(run_command(executable + " --suite=NoSuchSuite", &exit_code));

        EXPECT_NE(exit_code, 0) << "An empty selection should fail the run. Output: " << output;
        EXPECT_TRUE(output.find("No tests match the filter \"NoSuchSuite.*\"") != std::string::npos)
            << "Missing message naming the filter. Output: " << output;
        EXPECT_TRUE(output.find("NO TESTS RAN. RUN FAILED.") != std::string::npos)
            << "Missing failed verdict line. Output: " << output;
        EXPECT_TRUE(output.find("ALL TESTS PASSED!") == std::string::npos)
            << "The verdict should not say the run passed. Output: " << output;
    }

    // Test 2: a test name that matches nothing fails the run
    {
        std::string output = strip_ansi(run_command(executable + " --test=MathSuite.NoSuchTest", &exit_code));

        EXPECT_NE(exit_code, 0) << "An empty selection should fail the run. Output: " << output;
        EXPECT_TRUE(output.find("No tests match the filter \"MathSuite.NoSuchTest\"") != std::string::npos)
            << "Missing message naming the filter. Output: " << output;
        EXPECT_TRUE(output.find("NO TESTS RAN. RUN FAILED.") != std::string::npos)
            << "Missing failed verdict line. Output: " << output;
    }

    // Test 3: plain run() honors a command-line filter and names it
    {
        std::string output = strip_ansi(run_command(executable + " --all \"--gtest_filter=NoSuch*\"", &exit_code));

        EXPECT_NE(exit_code, 0) << "An empty selection should fail the run. Output: " << output;
        EXPECT_TRUE(output.find("No tests match the filter \"NoSuch*\"") != std::string::npos)
            << "Missing message naming the filter. Output: " << output;
        EXPECT_TRUE(output.find("ALL TESTS PASSED!") == std::string::npos)
            << "The verdict should not say the run passed. Output: " << output;
    }

    // Test 4: help and list modes run no tests and still exit 0
    {
        std::string output = strip_ansi(run_command(executable + " --all --gtest_help", &exit_code));

        EXPECT_EQ(exit_code, 0) << "--gtest_help should exit 0. Output: " << output;
        EXPECT_TRUE(output.find("No tests to run") == std::string::npos)
            << "--gtest_help should not report an empty selection. Output: " << output;

        output =
            strip_ansi(run_command(executable + " --all --gtest_list_tests \"--gtest_filter=NoSuch*\"", &exit_code));

        EXPECT_EQ(exit_code, 0) << "--gtest_list_tests should exit 0. Output: " << output;
    }
}

TEST_F(ExampleTests, CrashExampleRuns)
{
    std::string executable = get_executable_path("crash");

    ASSERT_TRUE(executable_exists(executable)) << "Crash example executable not found: " << executable;

    // Without a --run-* flag only the basic tests run
    std::string output = run_command(executable);

    EXPECT_TRUE(output.find("testcoe Crash Handling Example") != std::string::npos) << "Missing crash example header";

    EXPECT_TRUE(output.find("BasicTests") != std::string::npos) << "Missing BasicTests in crash example";

    bool has_skip_message =
        (output.find("Skipping") != std::string::npos) || (output.find("SKIP") != std::string::npos) ||
        (output.find("skipped") != std::string::npos) || (output.find("disabled") != std::string::npos);

    EXPECT_TRUE(has_skip_message) << "Crash tests should be skipped by default. Output: " << output;
}

// EXPECT_DEATH must pass cleanly under testcoe's handlers (see the internal_run_death_test guard in src/testcoe.cpp)
TEST_F(ExampleTests, CrashExampleDeathTestPassesCleanly)
{
    std::string executable = get_executable_path("crash");
    ASSERT_TRUE(executable_exists(executable)) << "Crash example executable not found: " << executable;

    // The default is threadsafe, and the crash handlers only collide with a fast child
    scoped_env_var style("GTEST_DEATH_TEST_STYLE", "fast");

    int exit_code = -1;
    std::string output = run_command(executable + " --run-death-test", &exit_code);

    EXPECT_EQ(exit_code, 0) << "EXPECT_DEATH regression test should exit 0 (gtest reports it as passed). Output: "
                            << output;

    EXPECT_TRUE(output.find("TEST TERMINATED BY") == std::string::npos)
        << "testcoe's own crash handler must not fire for a passing EXPECT_DEATH test. Output: " << output;

    EXPECT_TRUE(output.find("ALL TESTS PASSED") != std::string::npos)
        << "Death test run should report success via testcoe's own summary. Output: " << output;
}

// Same as above with the threadsafe death test style, where the child runs the binary again
TEST_F(ExampleTests, CrashExampleExitDeathTestPassesCleanly)
{
    std::string executable = get_executable_path("crash");
    ASSERT_TRUE(executable_exists(executable)) << "Crash example executable not found: " << executable;

    int exit_code = -1;
    std::string output = run_command(executable + " --run-exit-death-test", &exit_code);

    EXPECT_EQ(exit_code, 0) << "EXPECT_EXIT regression test should exit 0. Output: " << output;

    EXPECT_TRUE(output.find("TEST TERMINATED BY") == std::string::npos)
        << "testcoe's own crash handler must not fire for a passing EXPECT_EXIT test. Output: " << output;

    EXPECT_TRUE(output.find("ALL TESTS PASSED") != std::string::npos)
        << "Death test run should report success via testcoe's own summary. Output: " << output;
}

// run_suite() sets a filter, which must not replace the one Google Test gives the child
TEST_F(ExampleTests, CrashExampleSuiteDeathTestChildKeepsItsFilter)
{
    std::string executable = get_executable_path("crash");
    ASSERT_TRUE(executable_exists(executable)) << "Crash example executable not found: " << executable;

    int exit_code = -1;
    const std::string output = run_command(executable + " --run-death-suite", &exit_code);

    EXPECT_EQ(exit_code, 0) << "The death test should pass in a run_suite() run. Output: " << output;
}

TEST_F(ExampleTests, CrashExampleHandlesCrashes)
{
    std::string executable = get_executable_path("crash");

    ASSERT_TRUE(executable_exists(executable)) << "Crash example executable not found: " << executable;

    int exit_code = -1;
    std::string crash_output = run_command(executable + " --run-segfault", &exit_code);

    EXPECT_NE(exit_code, 0) << "Crash example should exit non-zero after a segfault. Output: " << crash_output;

    EXPECT_TRUE(crash_output.find("TEST TERMINATED BY") != std::string::npos)
        << "Missing crash termination message. Output: " << crash_output;

    EXPECT_TRUE(crash_output.find("END OF CRASH REPORT") != std::string::npos)
        << "Missing end-of-crash-report marker. Output: " << crash_output;

    EXPECT_TRUE(crash_output.find("testcoe-crash-printf-marker") == std::string::npos)
        << "printf output of the crashing test should stay hidden. Output: " << crash_output;

#if TESTCOE_TEST_EXPECT_FUNCTION_NAMES
    EXPECT_TRUE(crash_output.find("testcoe_crash_example_null_write") != std::string::npos)
        << "Missing crashing function name in stack trace. Output: " << crash_output;
#endif

#if TESTCOE_TEST_EXPECT_SOURCE_LOCATIONS
    EXPECT_TRUE(crash_output.find("crash_tests.cpp:") != std::string::npos)
        << "Missing source file:line in stack trace. Output: " << crash_output;

    EXPECT_TRUE(crash_output.find("testcoe-crash-site") != std::string::npos)
        << "Missing source snippet in stack trace. Output: " << crash_output;
#endif
}

// MinGW paths start with a drive letter, so they don't fit the joined form
#if TESTCOE_TEST_EXPECT_SOURCE_LOCATIONS && !defined(_WIN32)
TEST_F(ExampleTests, CrashExampleRepairsJoinedSourcePath)
{
    std::string executable = get_executable_path("crash");
    ASSERT_TRUE(executable_exists(executable)) << "Crash example executable not found: " << executable;

    const std::string output = run_command(executable + " --run-joined-source");

    EXPECT_TRUE(output.find("crash_source_tests.cpp:") != std::string::npos)
        << "Missing source file:line in stack trace. Output: " << output;
    EXPECT_TRUE(output.find("testcoe-joined-dir") == std::string::npos)
        << "The joined path should be repaired. Output: " << output;

    // The line marked with > has to be the one that crashed, not only one of the lines around it
    const std::size_t marked = output.find("\n  > ");
    ASSERT_NE(marked, std::string::npos) << "Missing source snippet in stack trace. Output: " << output;
    const std::string marked_line = output.substr(marked + 1, output.find('\n', marked + 1) - marked - 1);
    EXPECT_TRUE(marked_line.find("testcoe-crash-site") != std::string::npos)
        << "The wrong line is marked: " << marked_line;
}
#endif

TEST_F(ExampleTests, BasicExampleRepeatsTests)
{
    std::string executable = get_executable_path("basic");
    ASSERT_TRUE(executable_exists(executable)) << "Basic example executable not found: " << executable;

    // The intentional failure is filtered out, so a non-zero exit means the second round broke
    int exit_code = -1;
    std::string output =
        run_command(executable + " --gtest_filter=-MathTest.IntentionalFail --gtest_repeat=2", &exit_code);

    EXPECT_EQ(exit_code, 0) << "Repeated run should exit 0. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleRepeatKeepsEarlierRoundFailures)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;
    const std::string command = executable + " --fail-first-round --suite=MathSuite";

    // Test 1: a failure in the first round only is listed and fails the run
    {
        int exit_code = -1;
        const std::string output = strip_ansi(run_command(command + " --gtest_repeat=2", &exit_code));

        EXPECT_NE(exit_code, 0) << "The first round failed. Output: " << output;
        EXPECT_TRUE(output.find("Failed Tests: 0") != std::string::npos)
            << "Counts should cover the last round. Output: " << output;
        EXPECT_TRUE(output.find("Addition (round 1):") != std::string::npos)
            << "Missing the failure with its round. Output: " << output;
        EXPECT_TRUE(output.find("TESTS FAILED IN AN EARLIER ROUND, RUN FAILED.") != std::string::npos)
            << "Missing the failed verdict line. Output: " << output;
        EXPECT_TRUE(output.find("ALL TESTS PASSED") == std::string::npos)
            << "A failed run should not say all passed. Output: " << output;
    }

    // Test 2: without repeat there is no round label
    {
        const std::string output = strip_ansi(run_command(command));

        EXPECT_TRUE(output.find("Addition:") != std::string::npos) << "Missing the failure. Output: " << output;
        EXPECT_TRUE(output.find("(round") == std::string::npos) << "Unexpected round label. Output: " << output;
    }
}

TEST_F(ExampleTests, FilterExampleRepeatSkippedAsFailed)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;
    const std::string command = executable + " --skip-first-round --suite=MathSuite --gtest_repeat=2";

    scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "1");

    int exit_code = -1;
    const std::string output = strip_ansi(run_command(command, &exit_code));

    EXPECT_NE(exit_code, 0) << "A skip in the first round should fail the run. Output: " << output;
    EXPECT_TRUE(output.find("TESTCOE_SKIPPED_AS_FAILED IS SET, RUN FAILED.") != std::string::npos)
        << "The verdict should say the run failed. Output: " << output;
    EXPECT_TRUE(output.find("Skipped Tests: 0") != std::string::npos)
        << "Counts should cover the last round. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleSecondRunStartsClean)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    int exit_code = -1;
    const std::string output =
        strip_ansi(run_command(executable + " --fail-first-round --suites=MathSuite,MathSuite", &exit_code));

    EXPECT_EQ(exit_code, 0) << "The second run passes. Output: " << output;
    EXPECT_TRUE(output.find("ALL TESTS PASSED!") != std::string::npos)
        << "The second run should not report the first run's failure. Output: " << output;
    EXPECT_TRUE(output.find("EARLIER ROUND") == std::string::npos)
        << "A second run is not a repeat round. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleSecondRunTimesItself)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    const std::string output = strip_ansi(run_command(executable + " --slow-first-round --suites=MathSuite,MathSuite"));

    const std::size_t second_time = output.rfind("Time Elapsed: ");
    ASSERT_NE(second_time, std::string::npos) << "Missing elapsed time. Output: " << output;
    EXPECT_EQ(output.find("Time Elapsed: 0 seconds", second_time), second_time)
        << "The second run should not count the first one. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleGridShowsOnlySelectedTest)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    const std::string output = strip_ansi(run_command(executable + " --test=MathSuite.Division"));

    EXPECT_TRUE(output.find("MathSuite P (1/1)") != std::string::npos) << "Expected one cell. Output: " << output;
    EXPECT_TRUE(output.find("Completed: 1/1 (P: 1") != std::string::npos) << "Wrong counts. Output: " << output;
    for (const char *suite : {"StringSuite", "VectorSuite", "SkipSuite", "SkipManySuite", "SetupSuite"})
        EXPECT_TRUE(output.find(suite) == std::string::npos) << suite << " has nothing to run. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleGridLeavesOutDisabledTest)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    const std::string output = strip_ansi(run_command(executable + " --suite=MathSuite --skip-first-round"));

    EXPECT_TRUE(output.find("MathSuite PSPP (4/4)") != std::string::npos) << "Wrong cells. Output: " << output;
    EXPECT_TRUE(output.find("Total Tests: 4") != std::string::npos) << "Wrong total. Output: " << output;
    EXPECT_TRUE(output.find("StringSuite") == std::string::npos) << "Unexpected suite. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleSecondRunShowsOnlyItsSuite)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    const std::string output = strip_ansi(run_command(executable + " --suites=StringSuite,MathSuite"));

    const std::size_t first_end = output.find("ALL TESTS PASSED!");
    ASSERT_NE(first_end, std::string::npos) << "Missing first verdict. Output: " << output;
    EXPECT_LT(output.find("StringSuite PPP (3/3)"), first_end) << "Missing the first run's grid. Output: " << output;
    EXPECT_EQ(output.find("StringSuite", first_end), std::string::npos)
        << "The second run should not show the first run's suite. Output: " << output;
}

TEST_F(ExampleTests, FilterExampleShuffleKeepsCellsInPlace)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    // With this seed Subtraction doesn't run second
    const std::string output = strip_ansi(
        run_command(executable + " --suite=MathSuite --skip-first-round --gtest_shuffle --gtest_random_seed=3"));

    EXPECT_TRUE(output.find("MathSuite PSPP (4/4)") != std::string::npos)
        << "The skip should stay in Subtraction's cell. Output: " << output;
}

TEST_F(ExampleTests, DefaultMainRunsSelectedTests)
{
    std::string executable = get_executable_path("default_main");
    ASSERT_TRUE(executable_exists(executable)) << "Default main example executable not found: " << executable;

    int exit_code = -1;

    // Test 1: no arguments runs every suite
    {
        scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "");
        const std::string output = strip_ansi(run_command(executable, &exit_code));

        EXPECT_EQ(exit_code, 0) << "All tests should pass. Output: " << output;
        for (const char *row : {"GreetingTests             PP (2/2)", "Numbers/NumberTests       PPP (3/3)",
                                "ChildFilterTests          PP (2/2)", "GreetingTests/LengthTests PP (2/2)",
                                "SizeTests/0               P (1/1)", "SizeTests/1               P (1/1)",
                                "SkipTests                 S (1/1)", "DeathStyleTests           PP (2/2)"})
            EXPECT_TRUE(output.find(row) != std::string::npos) << "Missing " << row << ". Output: " << output;
    }

    // Test 2: --suite, --test and GTEST_FILTER leave the other suites out of the grid
    {
        struct selection_case
        {
            std::string arguments;
            std::string env_filter;
            std::string cells;
        };

        const std::vector<selection_case> cases = {
            {" --suite=GreetingTests", "", "GreetingTests PP (2/2)"},
            {" --test=GreetingTests.SaysHello", "", "GreetingTests P (1/1)"},
            {"", "GreetingTests.*", "GreetingTests PP (2/2)"},
        };

        for (const auto &[arguments, env_filter, cells] : cases)
        {
            scoped_env_var filter("GTEST_FILTER", env_filter);
            const std::string output = strip_ansi(run_command(executable + arguments, &exit_code));

            EXPECT_EQ(exit_code, 0) << arguments << " should pass. Output: " << output;
            EXPECT_TRUE(output.find(cells) != std::string::npos) << arguments << ": wrong cells. Output: " << output;
            for (const char *suite : {"NumberTests", "ChildFilterTests"})
                EXPECT_TRUE(output.find(suite) == std::string::npos)
                    << arguments << ": unexpected " << suite << ". Output: " << output;
        }
    }

    // Test 3: --suite wins over GTEST_FILTER
    {
        scoped_env_var filter("GTEST_FILTER", "GreetingTests.*");
        const std::string output = strip_ansi(run_command(executable + " --suite=ChildFilterTests", &exit_code));

        EXPECT_EQ(exit_code, 0) << "The selected suite should pass. Output: " << output;
        EXPECT_TRUE(output.find("ChildFilterTests PP (2/2)") != std::string::npos)
            << "Missing the --suite selection. Output: " << output;
        EXPECT_TRUE(output.find("GreetingTests") == std::string::npos)
            << "GTEST_FILTER should lose to --suite. Output: " << output;
    }

    // Test 4: a suite name that matches nothing fails the run
    {
        const std::string output = strip_ansi(run_command(executable + " --suite=NoSuchSuite", &exit_code));

        EXPECT_EQ(exit_code, 1) << "An empty selection should fail the run. Output: " << output;
        EXPECT_TRUE(output.find("No tests match the filter \"NoSuchSuite.*\"") != std::string::npos)
            << "Missing message naming the filter. Output: " << output;
    }
}

TEST_F(ExampleTests, DefaultMainRepeatsTests)
{
    std::string executable = get_executable_path("default_main");
    ASSERT_TRUE(executable_exists(executable)) << "Default main example executable not found: " << executable;
    const std::string command = executable + " --test=GreetingTests.DISABLED_AlwaysFails --repeat=2";
    scoped_env_var run_disabled("GTEST_ALSO_RUN_DISABLED_TESTS", "1");

    // The second run also checks that --repeat wins over GTEST_REPEAT
    for (const char *env_repeat : {"", "3"})
    {
        scoped_env_var repeat("GTEST_REPEAT", env_repeat);
        int exit_code = -1;
        const std::string output = strip_ansi(run_command(command, &exit_code));

        EXPECT_NE(exit_code, 0) << "The test always fails. Output: " << output;
        EXPECT_TRUE(output.find("DISABLED_AlwaysFails (round 1):") != std::string::npos)
            << "Missing the first round's failure. Output: " << output;
        EXPECT_TRUE(output.find("DISABLED_AlwaysFails (round 2):") != std::string::npos)
            << "Missing the second round's failure. Output: " << output;
        EXPECT_TRUE(output.find("(round 3)") == std::string::npos) << "Expected two rounds. Output: " << output;
    }
}

TEST_F(ExampleTests, DefaultMainHelpAndList)
{
    std::string executable = get_executable_path("default_main");
    ASSERT_TRUE(executable_exists(executable)) << "Default main example executable not found: " << executable;

    const std::string grid_marker = " tests... Completed: ";
    int exit_code = -1;

    // Test 1: --help lists the flags and suites and runs nothing, whatever comes after it
    for (const char *arguments : {" --help", " --help --bogus"})
    {
        const std::string output = strip_ansi(run_command(executable + arguments, &exit_code));

        EXPECT_EQ(exit_code, 0) << "--help should exit 0. Output: " << output;
        for (const char *text :
             {"Usage: default_main_example", "--help", "--suite=NAME", "--test=SUITE.TEST", "--filter=PATTERN",
              "--repeat=N", "--list", "GreetingTests              Builds greeting messages\n",
              "Numbers/NumberTests        Checks even numbers\n",
              "GreetingTests/LengthTests  Checks greeting lengths\n",
              "SizeTests/1                Checks empty containers\n", "ChildFilterTests\n", "SkipTests\n",
              "DeathStyleTests\n", "Numbers/DISABLED_OddTests\n"})
            EXPECT_TRUE(output.find(text) != std::string::npos) << "Missing " << text << ". Output: " << output;
        for (const std::string &text :
             {grid_marker, std::string("--gtest_"), std::string("Installing signal handlers")})
            EXPECT_TRUE(output.find(text) == std::string::npos) << "Unexpected " << text << ". Output: " << output;
    }

    // Test 2: --list prints every test name, one per line, and nothing else
    {
        const std::string output = strip_ansi(run_command(executable + " --list", &exit_code));

        EXPECT_EQ(exit_code, 0) << "--list should exit 0. Output: " << output;
        EXPECT_EQ(output, "GreetingTests.SaysHello\n"
                          "GreetingTests.EmptyNameIsAllowed\n"
                          "GreetingTests.DISABLED_AlwaysFails\n"
                          "SizeTests/0.StartsEmpty\n"
                          "SizeTests/1.StartsEmpty\n"
                          "ChildFilterTests.StaysOutOfDeathTestChild\n"
                          "ChildFilterTests.ExitDeathTest\n"
                          "SkipTests.NeedsAudioDevice\n"
                          "DeathStyleTests.ChildHasOtherThreads\n"
                          "DeathStyleTests.MatchesExpectedStyle\n"
                          "Numbers/NumberTests.IsEven/0\n"
                          "Numbers/NumberTests.IsEven/1\n"
                          "Numbers/NumberTests.IsEven/2\n"
                          "GreetingTests/LengthTests.IsShort/0\n"
                          "GreetingTests/LengthTests.IsShort/1\n"
                          "Numbers/DISABLED_OddTests.IsOdd/0\n"
                          "Numbers/DISABLED_OddTests.IsOdd/1\n");
    }

    // Test 3: a listed name works with --test
    {
        const std::string output =
            strip_ansi(run_command(executable + " --test=Numbers/NumberTests.IsEven/0", &exit_code));

        EXPECT_EQ(exit_code, 0) << "A listed test should run. Output: " << output;
        EXPECT_TRUE(output.find("Numbers/NumberTests P (1/1)") != std::string::npos)
            << "Missing the selected test. Output: " << output;
    }
}

TEST_F(ExampleTests, DefaultMainRejectsBadArguments)
{
    std::string executable = get_executable_path("default_main");
    ASSERT_TRUE(executable_exists(executable)) << "Default main example executable not found: " << executable;

    struct argument_case
    {
        std::string before;
        std::string bad;
    };

    const std::vector<argument_case> cases = {
        {"", "--bogus"},
        {"", "extra"},
        {"", "--suite"},
        {"", "--suite="},
        {"", "--suite=A:B"},
        {"", "--suite=-A"},
        {"", "\"--suite=A*\""},
        {"", "\"--suite=A?\""},
        {"", "--test=NoDot"},
        {"", "--test=.B"},
        {"", "--test=A."},
        {"", "--test=A.B:A.C"},
        {"", "--repeat=0"},
        {"", "--repeat=abc"},
        {"", "--repeat=2x"},
        {"--suite=GreetingTests ", "--suite=NumberTests"},
        {"--suite=GreetingTests ", "--test=GreetingTests.SaysHello"},
        {"--test=GreetingTests.SaysHello ", "--suite=GreetingTests"},
        {"--repeat=2 ", "--repeat=3"},
        {"", "--filter="},
        {"--filter=GreetingTests.SaysHello ", "--filter=NumberTests.IsEven"},
        {"--suite=GreetingTests ", "--filter=NumberTests.IsEven"},
        {"--filter=GreetingTests.SaysHello ", "--suite=GreetingTests"},
        {"--filter=GreetingTests.SaysHello ", "--test=GreetingTests.SaysHello"},
        {"", "--gtest_fliter=X"},
        {"", "--gtest_repeat=2"},
        {"", "\"--gtest_filter=A.*\""},
        {"", "--gtest_list_tests"},
        {"", "--gtest_help"},
        {"", "--gtest_flagfile=flags.txt"},
    };

    for (const auto &entry : cases)
    {
        int exit_code = -1;
        const std::string output = strip_ansi(run_command(executable + " " + entry.before + entry.bad, &exit_code));

        std::string name = entry.bad;
        std::erase(name, '"');

        const std::size_t error = output.find("Error: ");
        ASSERT_NE(error, std::string::npos) << entry.bad << ": missing error. Output: " << output;
        const std::string error_line = output.substr(error, output.find('\n', error) - error);

        EXPECT_EQ(exit_code, 1) << entry.bad << " should exit 1. Output: " << output;
        EXPECT_TRUE(error_line.find("\"" + name + "\"") != std::string::npos)
            << "The error should name " << entry.bad << ". Output: " << output;
        const bool is_pattern = name.find_first_of("*?:") != std::string::npos || name == "--suite=-A";
        if (is_pattern && (name.starts_with("--suite=") || name.starts_with("--test=")))
        {
            EXPECT_TRUE(error_line.find("use --filter= for it") != std::string::npos)
                << entry.bad << " should point to --filter=. Output: " << output;
        }
        EXPECT_TRUE(output.find("Run with --help") != std::string::npos)
            << entry.bad << ": missing the --help line. Output: " << output;
        EXPECT_TRUE(output.find(" tests... Completed: ") == std::string::npos)
            << entry.bad << " should run nothing. Output: " << output;
    }
}

TEST_F(ExampleTests, DefaultMainTestsAreDiscoveredByCTest)
{
    std::string executable = get_executable_path("default_main");
    ASSERT_TRUE(executable_exists(executable)) << "Default main example executable not found: " << executable;

    std::string ctest =
        std::string("\"") + TESTCOE_CTEST_PATH + "\" --test-dir \"" + TESTCOE_DEFAULT_MAIN_EXAMPLE_BINARY_DIR + "\"";
    if (!std::string_view(TESTCOE_TEST_CONFIG).empty()) ctest += std::string(" -C \"") + TESTCOE_TEST_CONFIG + "\"";

    const auto run_ctest = [&](const std::string &arguments, int &exit_code)
    {
        std::string command = ctest + arguments;
#ifdef _WIN32
        // cmd /c strips the outer pair of quotes
        command = "\"" + command + "\"";
#endif
        return strip_ansi(run_command(command, &exit_code));
    };

    scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "");
    int exit_code = -1;

    // Test 1: ctest has one test for each --list name, in the same order
    {
        const std::string list = strip_ansi(run_command(executable + " --list", &exit_code));
        ASSERT_EQ(exit_code, 0) << "--list should exit 0. Output: " << list;

        const std::string output = run_ctest(" -N", exit_code);
        ASSERT_EQ(exit_code, 0) << "ctest -N should exit 0. Output: " << output;

        std::string names;
        std::istringstream lines(output);
        for (std::string line; std::getline(lines, line);)
        {
            const std::size_t colon = line.find(": ");
            if (!line.starts_with("  Test ") || colon == std::string::npos) continue;

            const std::string name = line.substr(colon + 2);
            names += name.substr(0, name.find(' ')) + "\n";
        }
        EXPECT_EQ(names, list) << "ctest -N output: " << output;
    }

    // Test 2: the run passes, and reports the disabled and skipped tests
    {
        const std::string output = run_ctest(" --output-on-failure", exit_code);

        EXPECT_EQ(exit_code, 0) << "ctest should pass. Output: " << output;
        for (const char *text :
             {"GreetingTests.DISABLED_AlwaysFails (Disabled)", "Numbers/DISABLED_OddTests.IsOdd/0 (Disabled)",
              "Numbers/DISABLED_OddTests.IsOdd/1 (Disabled)", "SkipTests.NeedsAudioDevice (Skipped)"})
            EXPECT_TRUE(output.find(text) != std::string::npos) << "Missing " << text << ". Output: " << output;
    }

    // Test 3: a global environment that skips shows every test as skipped
    {
        scoped_env_var no_device("DEFAULT_MAIN_NO_DEVICE", "1");
        const std::string output = run_ctest(" -R \"GreetingTests.SaysHello\"", exit_code);

        EXPECT_EQ(exit_code, 0) << "A skip should not fail ctest. Output: " << output;
        EXPECT_TRUE(output.find("GreetingTests.SaysHello (Skipped)") != std::string::npos)
            << "The test never ran. Output: " << output;
    }

    // Test 4: a ctest test runs only its own test
    {
        const std::string output = run_ctest(" -V -R \"GreetingTests.SaysHello\"", exit_code);

        EXPECT_EQ(exit_code, 0) << "The test should pass. Output: " << output;
        EXPECT_TRUE(output.find("Completed: 1/1") != std::string::npos)
            << "Expected one test in the grid. Output: " << output;
    }
}

// The child gets --suite and --repeat too. If they changed what it runs, the first test in the suite would end it with
// the wrong exit code.
TEST_F(ExampleTests, DefaultMainDeathTestChildKeepsItsFilter)
{
    std::string executable = get_executable_path("default_main");
    ASSERT_TRUE(executable_exists(executable)) << "Default main example executable not found: " << executable;

    int exit_code = -1;
    const std::string output = strip_ansi(run_command(executable + " --suite=ChildFilterTests --repeat=2", &exit_code));

    EXPECT_EQ(exit_code, 0) << "The death test should pass in both rounds. Output: " << output;
}

TEST_F(ExampleTests, DefaultMainReadsTestcoeVariables)
{
    std::string executable = get_executable_path("default_main");
    ASSERT_TRUE(executable_exists(executable)) << "Default main example executable not found: " << executable;

    int exit_code = -1;

    // Test 1: TESTCOE_FILTER narrows the grid
    {
        scoped_env_var filter("TESTCOE_FILTER", "GreetingTests.*");
        const std::string output = strip_ansi(run_command(executable, &exit_code));

        EXPECT_EQ(exit_code, 0) << "The selection should pass. Output: " << output;
        EXPECT_TRUE(output.find("GreetingTests PP (2/2)") != std::string::npos) << "Wrong cells. Output: " << output;
        EXPECT_TRUE(output.find("NumberTests") == std::string::npos) << "Unexpected suite. Output: " << output;
    }

    // Test 2: TESTCOE_OUTPUT writes the file, which holds the seed only when shuffle is on
    {
        const std::string path = ::testing::TempDir() + "testcoe_variables.xml";
        std::remove(path.c_str());
        scoped_env_var xml_output("TESTCOE_OUTPUT", "xml:" + path);
        scoped_env_var shuffle("TESTCOE_SHUFFLE", "1");
        scoped_env_var seed("TESTCOE_RANDOM_SEED", "1234");
        const std::string output = strip_ansi(run_command(executable, &exit_code));

        EXPECT_EQ(exit_code, 0) << "All tests should pass. Output: " << output;
        std::stringstream xml;
        xml << std::ifstream(path).rdbuf();
        EXPECT_TRUE(xml.str().find("random_seed=\"1234\"") != std::string::npos)
            << "Missing the XML file or its seed. File: " << xml.str() << " Output: " << output;
        std::remove(path.c_str());
    }

    // Test 3: TESTCOE_ALSO_RUN_DISABLED_TESTS runs the disabled test
    {
        scoped_env_var run_disabled("TESTCOE_ALSO_RUN_DISABLED_TESTS", "1");
        const std::string output = strip_ansi(run_command(executable + " --suite=GreetingTests", &exit_code));

        EXPECT_EQ(exit_code, 1) << "The disabled test always fails. Output: " << output;
        EXPECT_TRUE(output.find("DISABLED_AlwaysFails") != std::string::npos) << "Missing it. Output: " << output;
    }

    // Test 4: TESTCOE_ wins over GTEST_, for a string and for a bool turned off with "0"
    {
        scoped_env_var gtest_filter("GTEST_FILTER", "SkipTests.*");
        scoped_env_var filter("TESTCOE_FILTER", "GreetingTests.*");
        scoped_env_var gtest_run_disabled("GTEST_ALSO_RUN_DISABLED_TESTS", "1");
        scoped_env_var run_disabled("TESTCOE_ALSO_RUN_DISABLED_TESTS", "0");
        const std::string output = strip_ansi(run_command(executable, &exit_code));

        EXPECT_EQ(exit_code, 0) << "The disabled test should stay off. Output: " << output;
        EXPECT_TRUE(output.find("GreetingTests PP (2/2)") != std::string::npos) << "Wrong cells. Output: " << output;
        EXPECT_TRUE(output.find("SkipTests") == std::string::npos) << "GTEST_FILTER should lose. Output: " << output;
    }

    // Test 5: --suite wins over TESTCOE_FILTER
    {
        scoped_env_var filter("TESTCOE_FILTER", "GreetingTests.*");
        const std::string output = strip_ansi(run_command(executable + " --suite=ChildFilterTests", &exit_code));

        EXPECT_EQ(exit_code, 0) << "The selected suite should pass. Output: " << output;
        EXPECT_TRUE(output.find("ChildFilterTests PP (2/2)") != std::string::npos)
            << "Missing the --suite selection. Output: " << output;
        EXPECT_TRUE(output.find("GreetingTests") == std::string::npos)
            << "TESTCOE_FILTER should lose to --suite. Output: " << output;
    }
}

TEST_F(ExampleTests, DefaultMainFilterFlag)
{
    std::string executable = get_executable_path("default_main");
    ASSERT_TRUE(executable_exists(executable)) << "Default main example executable not found: " << executable;

    int exit_code = -1;

    // Test 1: the pattern narrows the grid and wins over both variables
    {
        scoped_env_var gtest_filter("GTEST_FILTER", "SkipTests.*");
        scoped_env_var filter("TESTCOE_FILTER", "SkipTests.*");
        const std::string output = strip_ansi(run_command(executable + " \"--filter=Greeting*.*-*/*\"", &exit_code));

        EXPECT_EQ(exit_code, 0) << "The selection should pass. Output: " << output;
        EXPECT_TRUE(output.find("GreetingTests PP (2/2)") != std::string::npos) << "Wrong cells. Output: " << output;
        for (const char *suite : {"SkipTests", "NumberTests", "LengthTests"})
            EXPECT_TRUE(output.find(suite) == std::string::npos) << "Unexpected " << suite << ". Output: " << output;
    }

    // Test 2: a death test passes, and its child keeps its own filter
    {
        const std::string output = strip_ansi(run_command(executable + " \"--filter=ChildFilterTests.*\"", &exit_code));

        EXPECT_EQ(exit_code, 0) << "The death test should pass. Output: " << output;
        EXPECT_TRUE(output.find("ChildFilterTests PP (2/2)") != std::string::npos) << "Wrong cells. Output: " << output;
    }
}

TEST_F(ExampleTests, FilterExampleTestcoeFilterPrecedence)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    scoped_env_var filter("TESTCOE_FILTER", "MathSuite.*");
    int exit_code = -1;

    // Test 1: the command-line flag, run_suite() and a flag set before init() all win
    for (const char *arguments :
         {" --all \"--gtest_filter=StringSuite.*\"", " --suite=StringSuite", " --filter-before-init"})
    {
        const std::string output = strip_ansi(run_command(executable + arguments, &exit_code));

        EXPECT_EQ(exit_code, 0) << arguments << " should pass. Output: " << output;
        EXPECT_TRUE(output.find("StringSuite PPP (3/3)") != std::string::npos)
            << arguments << ": wrong cells. Output: " << output;
        EXPECT_TRUE(output.find("MathSuite P") == std::string::npos)
            << arguments << ": TESTCOE_FILTER should lose. Output: " << output;
    }

    // Test 2: init() without arguments reads the variable too
    {
        const std::string output = strip_ansi(run_command(executable + " --init-without-arguments", &exit_code));

        EXPECT_EQ(exit_code, 0) << "MathSuite should pass. Output: " << output;
        EXPECT_TRUE(output.find("MathSuite PPPP (4/4)") != std::string::npos) << "Wrong cells. Output: " << output;
        EXPECT_TRUE(output.find("StringSuite P") == std::string::npos) << "Unexpected suite. Output: " << output;
    }
}

// A fast child has no holder thread, so the lock test fails there
TEST_F(ExampleTests, DefaultMainDeathTestsAreThreadsafe)
{
    std::string executable = get_executable_path("default_main");
    ASSERT_TRUE(executable_exists(executable)) << "Default main example executable not found: " << executable;

    int exit_code = -1;
    const std::string output =
        strip_ansi(run_command(executable + " --test=DeathStyleTests.ChildHasOtherThreads", &exit_code));

    EXPECT_EQ(exit_code, 0) << "The death test should get the lock. Output: " << output;
}

TEST_F(ExampleTests, FastDeathTestStyleStillWins)
{
    std::string default_main = get_executable_path("default_main");
    ASSERT_TRUE(executable_exists(default_main)) << "Default main example executable not found: " << default_main;
    std::string filter_example = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(filter_example)) << "Filter example executable not found: " << filter_example;

    int exit_code = -1;

    // Test 1: GTEST_DEATH_TEST_STYLE=fast
    {
        scoped_env_var style("GTEST_DEATH_TEST_STYLE", "fast");
        scoped_env_var expected("DEFAULT_MAIN_EXPECT_DEATH_STYLE", "fast");
        const std::string output =
            strip_ansi(run_command(default_main + " --test=DeathStyleTests.MatchesExpectedStyle", &exit_code));

        EXPECT_EQ(exit_code, 0) << "The style should be fast. Output: " << output;
    }

    // Test 2: --gtest_death_test_style=fast
    {
        const std::string output = strip_ansi(run_command(
            filter_example + " --expect-fast-style --suite=DeathSuite --gtest_death_test_style=fast", &exit_code));

        EXPECT_EQ(exit_code, 0) << "The style should be fast. Output: " << output;
    }
}

// On Windows the death test child is told what it is on its command line, which init() without arguments never reads,
// so it would start children forever
#ifndef _WIN32
TEST_F(ExampleTests, FilterExampleDeathTestPassesWithInitWithoutArguments)
{
    std::string executable = get_executable_path("filter");
    ASSERT_TRUE(executable_exists(executable)) << "Filter example executable not found: " << executable;

    int exit_code = -1;
    const std::string output =
        strip_ansi(run_command(executable + " --init-without-arguments --suite=DeathSuite", &exit_code));

    EXPECT_EQ(exit_code, 0) << "The death test should pass. Output: " << output;
}

// argv[0] has no directory here, so a threadsafe child couldn't be started
TEST_F(ExampleTests, DefaultMainDeathTestPassesWhenStartedThroughPath)
{
    std::string executable = get_executable_path("default_main");
    ASSERT_TRUE(executable_exists(executable)) << "Default main example executable not found: " << executable;

    const std::size_t slash = executable.rfind('/');
    const std::string command = "cd \"" + ::testing::TempDir() + "\" && PATH=\"" + executable.substr(0, slash) +
                                ":$PATH\" " + executable.substr(slash + 1) + " --test=ChildFilterTests.ExitDeathTest";

    int exit_code = -1;
    const std::string output = strip_ansi(run_command(command, &exit_code));

    EXPECT_EQ(exit_code, 0) << "The death test should pass. Output: " << output;
}

TEST_F(ExampleTests, BasicExampleInteractiveRedrawsGrid)
{
    std::string executable = get_executable_path("basic");
    ASSERT_TRUE(executable_exists(executable)) << "Basic example executable not found: " << executable;

    int status = 0;
    const std::string output = run_on_terminal(executable, nullptr, status);

    // The basic example has one intentionally failing test
    EXPECT_TRUE(WIFEXITED(status) && WEXITSTATUS(status) != 0)
        << "Basic example should exit non-zero. Output: " << output;
    EXPECT_TRUE(output.find("\033[H\033[J") != std::string::npos)
        << "An interactive run should clear the screen for each redraw. Output: " << output;
    EXPECT_TRUE(output.find("1 TESTS FAILED") != std::string::npos) << "Missing failure summary. Output: " << output;
}

// Only an interactive run prints the grid of every round
TEST_F(ExampleTests, BasicExampleInteractiveRepeatRedrawsBothRounds)
{
    std::string executable = get_executable_path("basic");
    ASSERT_TRUE(executable_exists(executable)) << "Basic example executable not found: " << executable;

    int status = 0;
    const std::string output = run_on_terminal(executable, "--gtest_repeat=2", status);

    // The end of each round, plus the final grid
    const std::string full_grid = "Completed: 14/14";
    std::size_t full_grid_count = 0;
    for (std::size_t pos = output.find(full_grid); pos != std::string::npos; pos = output.find(full_grid, pos + 1))
        ++full_grid_count;

    EXPECT_TRUE(WIFEXITED(status) && WEXITSTATUS(status) != 0)
        << "Basic example should exit non-zero. Output: " << output;
    EXPECT_EQ(full_grid_count, 3u) << "Expected a complete grid for both rounds. Output: " << output;
}

TEST_F(ExampleTests, BasicExampleInteractiveHidesStdoutPrints)
{
    std::string executable = get_executable_path("basic");
    ASSERT_TRUE(executable_exists(executable)) << "Basic example executable not found: " << executable;

    int status = 0;
    const std::string output = run_on_terminal(executable, "--gtest_repeat=2", status);

    expect_stdout_hidden(output);
}
#endif

TEST_F(ExampleTests, ApiExampleRejectsMisuse)
{
    std::string executable = get_executable_path("api");
    ASSERT_TRUE(executable_exists(executable)) << "Api example executable not found: " << executable;

    scoped_env_var skipped_as_failed("TESTCOE_SKIPPED_AS_FAILED", "");

    int exit_code = -1;
    std::string output = strip_ansi(run_command(executable, &exit_code));

    // Test 1: every call before init() returns 1, and init() rejects null arguments
    {
        EXPECT_TRUE(output.find("Error: testcoe is not initialized") != std::string::npos)
            << "Missing not initialized error. Output: " << output;
        EXPECT_TRUE(output.find("run before init returned 1") != std::string::npos)
            << "Missing run() exit code before init. Output: " << output;
        EXPECT_TRUE(output.find("run(filter) before init returned 1") != std::string::npos)
            << "Missing run(filter) exit code before init. Output: " << output;
        EXPECT_TRUE(output.find("run_suite before init returned 1") != std::string::npos)
            << "Missing run_suite() exit code before init. Output: " << output;
        EXPECT_TRUE(output.find("run_test before init returned 1") != std::string::npos)
            << "Missing run_test() exit code before init. Output: " << output;
        EXPECT_TRUE(output.find("Error: Invalid arguments passed to testcoe::init") != std::string::npos)
            << "Missing init() error on null arguments. Output: " << output;
        EXPECT_TRUE(output.find("after init with null arguments: false") != std::string::npos)
            << "init() accepted null arguments. Output: " << output;
        EXPECT_TRUE(output.find("after init with a null argv: false") != std::string::npos)
            << "init() accepted a null argv. Output: " << output;
    }

    // Test 2: init() flips is_initialized(), and a second init() is ignored
    {
        EXPECT_TRUE(output.find("is_initialized: false") != std::string::npos)
            << "Missing is_initialized() false before init. Output: " << output;
        EXPECT_TRUE(output.find("is_initialized: true") != std::string::npos)
            << "Missing is_initialized() true after init. Output: " << output;
    }

    // Test 3: empty filters and names return 1
    {
        EXPECT_TRUE(output.find("Error: Empty test filter passed to testcoe::run") != std::string::npos)
            << "Missing run(\"\") error. Output: " << output;
        EXPECT_TRUE(output.find("run with an empty filter returned 1") != std::string::npos)
            << "Missing run(\"\") exit code. Output: " << output;
        EXPECT_TRUE(output.find("Error: Empty suite name passed to testcoe::run_suite") != std::string::npos)
            << "Missing run_suite(\"\") error. Output: " << output;
        EXPECT_TRUE(output.find("run_suite with an empty suite returned 1") != std::string::npos)
            << "Missing run_suite(\"\") exit code. Output: " << output;
        EXPECT_TRUE(output.find("Error: Empty suite name passed to testcoe::run_test") != std::string::npos)
            << "Missing run_test() error on an empty suite. Output: " << output;
        EXPECT_TRUE(output.find("run_test with an empty suite returned 1") != std::string::npos)
            << "Missing run_test() exit code on an empty suite. Output: " << output;
        EXPECT_TRUE(output.find("Error: Empty test name passed to testcoe::run_test") != std::string::npos)
            << "Missing run_test() error on an empty test. Output: " << output;
        EXPECT_TRUE(output.find("run_test with an empty test returned 1") != std::string::npos)
            << "Missing run_test() exit code on an empty test. Output: " << output;
    }

    // Test 4: run_main() prints the reason and returns 1 on a null argv or after init()
    {
        EXPECT_TRUE(output.find("Error: Invalid arguments passed to testcoe::run_main") != std::string::npos)
            << "Missing run_main() error on a null argv. Output: " << output;
        EXPECT_TRUE(output.find("run_main with a null argv returned 1") != std::string::npos)
            << "Missing run_main() exit code on a null argv. Output: " << output;
        EXPECT_TRUE(output.find("Error: testcoe is already initialized") != std::string::npos)
            << "Missing run_main() error after init. Output: " << output;
        EXPECT_TRUE(output.find("run_main after init returned 1") != std::string::npos)
            << "Missing run_main() exit code after init. Output: " << output;
    }

    // Test 5: nothing registered fails the run
    {
        EXPECT_NE(exit_code, 0) << "A run with no tests should fail. Output: " << output;
        EXPECT_TRUE(output.find("No tests to run") != std::string::npos)
            << "Missing empty run message. Output: " << output;
    }
}

TEST_F(ExampleTests, CrashExampleReportsRaisedSignals)
{
    std::string executable = get_executable_path("crash");
    ASSERT_TRUE(executable_exists(executable)) << "Crash example executable not found: " << executable;

    struct signal_case
    {
        const char *flag;
        const char *message;
    };

    const std::vector<signal_case> cases = {
#if !defined(_WIN32) || defined(_MSC_VER)
        // MinGW installs no handler for these two
        {"--run-sigfpe", "(SIGFPE: Floating point exception)"},
        {"--run-sigill", "(SIGILL: Illegal instruction)"},
#endif
        {"--run-sigterm", "(SIGTERM: Termination request)"},
        {"--run-sigint", "(SIGINT: Interrupt)"},
    };

    for (const auto &entry : cases)
    {
        int exit_code = -1;
        std::string output = run_command(executable + " " + entry.flag, &exit_code);

        EXPECT_NE(exit_code, 0) << entry.flag << " should exit non-zero. Output: " << output;
        EXPECT_TRUE(output.find("TEST TERMINATED BY SIGNAL") != std::string::npos)
            << entry.flag << ": missing crash termination message. Output: " << output;
        EXPECT_TRUE(output.find(entry.message) != std::string::npos)
            << entry.flag << ": missing signal description. Output: " << output;
    }
}

// TESTCOE_TEST_HOOK is read only by builds that define TESTCOE_ENABLE_TEST_HOOKS, which the test build does
TEST_F(ExampleTests, BasicExampleElapsedTimeWording)
{
    std::string executable = get_executable_path("basic");
    ASSERT_TRUE(executable_exists(executable)) << "Basic example executable not found: " << executable;

    // Test 1: 70 seconds reads as minutes and seconds
    {
        scoped_env_var hook("TESTCOE_TEST_HOOK", "elapsed_seconds=70");
        std::string output = strip_ansi(run_command(executable));
        EXPECT_TRUE(output.find("1 minutes and 10 seconds") != std::string::npos)
            << "Missing minutes wording. Output: " << output;
    }

    // Test 2: 3700 seconds reads as hours, minutes and seconds
    {
        scoped_env_var hook("TESTCOE_TEST_HOOK", "elapsed_seconds=3700");
        std::string output = strip_ansi(run_command(executable));
        EXPECT_TRUE(output.find("1 hours, 1 minutes and 40 seconds") != std::string::npos)
            << "Missing hours wording. Output: " << output;
    }

    // Test 3: a different hook name leaves the real duration alone
    {
        scoped_env_var hook("TESTCOE_TEST_HOOK", "elapsed_seconds_other=3700");
        std::string output = strip_ansi(run_command(executable));
        EXPECT_TRUE(output.find("hours") == std::string::npos) << "Unrelated hook name was applied. Output: " << output;
    }
}

#ifndef _WIN32
TEST_F(ExampleTests, CrashExampleSurvivesFailedSymbolLookup)
{
    std::string executable = get_executable_path("crash");
    ASSERT_TRUE(executable_exists(executable)) << "Crash example executable not found: " << executable;

    scoped_env_var hook("TESTCOE_TEST_HOOK", "dladdr_fail");
    int exit_code = -1;
    std::string output = run_command(executable + " --run-segfault", &exit_code);

    EXPECT_NE(exit_code, 0) << "Crash example should exit non-zero after a segfault. Output: " << output;
    EXPECT_TRUE(output.find("END OF CRASH REPORT") != std::string::npos)
        << "Missing end-of-crash-report marker. Output: " << output;
}
#endif

#ifdef __linux__
TEST_F(ExampleTests, CrashExampleEndsAfterHeapCorruption)
{
    std::string executable = get_executable_path("crash");
    ASSERT_TRUE(executable_exists(executable)) << "Crash example executable not found: " << executable;

    scoped_env_var hook("TESTCOE_TEST_HOOK", "crash_timeout=2");
    int status = 0;
    const std::string output = run_on_terminal(executable, "--run-heap-corruption", status);

    EXPECT_TRUE(output.find("TEST TERMINATED BY SIGNAL") != std::string::npos)
        << "Missing crash termination message. Output: " << output;
    ASSERT_TRUE(WIFSIGNALED(status)) << "The time limit should end the process. Status: " << status;
    EXPECT_EQ(WTERMSIG(status), SIGALRM) << "Output: " << output;
}
#endif

#if TESTCOE_TEST_EXPECT_SOURCE_LOCATIONS
TEST_F(ExampleTests, CrashExampleSurvivesUnreadableSource)
{
    std::string executable = get_executable_path("crash");
    ASSERT_TRUE(executable_exists(executable)) << "Crash example executable not found: " << executable;

    for (const char *flag : {"--run-short-source", "--run-missing-source"})
    {
        int exit_code = -1;
        std::string output = run_command(executable + " " + flag, &exit_code);

        EXPECT_NE(exit_code, 0) << flag << " should exit non-zero. Output: " << output;
        EXPECT_TRUE(output.find("TEST TERMINATED BY") != std::string::npos)
            << flag << ": missing crash termination message. Output: " << output;
        EXPECT_TRUE(output.find("END OF CRASH REPORT") != std::string::npos)
            << flag << ": the crash report didn't finish. Output: " << output;
    }
}
#endif

TEST_F(ExampleTests, AllExamplesExist)
{
    std::vector<std::string> examples = {"api", "basic", "crash", "default_main", "filter"};

    for (const auto &example : examples)
    {
        std::string exe = get_executable_path(example);
        EXPECT_TRUE(executable_exists(exe)) << "Missing example: " << exe;
    }
}

TEST_F(ExampleTests, ExampleExitCodes)
{
    std::string basic_cmd = get_executable_path("basic");

#ifdef _WIN32
    basic_cmd += " >NUL 2>&1";
#else
    basic_cmd += " >/dev/null 2>&1";
#endif

    int basic_result = system(basic_cmd.c_str());

    // On Unix system() returns the raw wait status (exit code * 256)
#ifndef _WIN32
    if (WIFEXITED(basic_result))
    {
        basic_result = WEXITSTATUS(basic_result);
    }
#endif

    EXPECT_LT(basic_result, 128) << "Basic example crashed with exit code: " << basic_result;

    std::string filter_cmd = get_executable_path("filter");
    filter_cmd += " --help";

#ifdef _WIN32
    filter_cmd += " >NUL 2>&1";
#else
    filter_cmd += " >/dev/null 2>&1";
#endif

    int filter_result = system(filter_cmd.c_str());

#ifndef _WIN32
    if (WIFEXITED(filter_result))
    {
        filter_result = WEXITSTATUS(filter_result);
    }
#endif

    EXPECT_EQ(filter_result, 0) << "Filter example help failed with exit code: " << filter_result;
}
