#include <gtest/gtest.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

bool g_fail_suite_setup = false;
bool g_fail_suite_teardown = false;
bool g_fail_first_round = false;
bool g_skip_first_round = false;
bool g_slow_first_round = false;
bool g_throw_in_addition = false;
bool g_expect_fast_style = false;

//==============================================================================
// MathSuite (basic math operations)
//==============================================================================

TEST(MathSuite, Addition)
{
    std::cout << "Running MathSuite.Addition" << std::endl;
    if (g_throw_in_addition) throw std::runtime_error("Thrown from MathSuite.Addition");
    if (g_fail_first_round)
    {
        g_fail_first_round = false; // so later --gtest_repeat rounds pass
        ADD_FAILURE() << "Failing in the first round only";
    }
    EXPECT_EQ(1 + 1, 2);
}

TEST(MathSuite, DISABLED_Modulo)
{
    std::cout << "Running MathSuite.Modulo" << std::endl;
    EXPECT_EQ(7 % 3, 1);
}

TEST(MathSuite, Subtraction)
{
    std::cout << "Running MathSuite.Subtraction" << std::endl;
    if (g_skip_first_round)
    {
        g_skip_first_round = false;
        GTEST_SKIP() << "Skipping in the first round only";
    }
    EXPECT_EQ(5 - 3, 2);
}

TEST(MathSuite, Multiplication)
{
    std::cout << "Running MathSuite.Multiplication" << std::endl;
    if (g_slow_first_round)
    {
        g_slow_first_round = false;
        std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    }
    EXPECT_EQ(2 * 3, 6);
}

TEST(MathSuite, Division)
{
    std::cout << "Running MathSuite.Division" << std::endl;
    EXPECT_EQ(6 / 2, 3);
}

//==============================================================================
// StringSuite (string operations)
//==============================================================================

TEST(StringSuite, Length)
{
    std::cout << "Running StringSuite.Length" << std::endl;
    EXPECT_EQ(std::string("hello").length(), 5);
}

TEST(StringSuite, Concatenation)
{
    std::cout << "Running StringSuite.Concatenation" << std::endl;
    EXPECT_EQ(std::string("hello") + " world", "hello world");
}

TEST(StringSuite, Comparison)
{
    std::cout << "Running StringSuite.Comparison" << std::endl;
    EXPECT_LT(std::string("abc"), "def");
}

//==============================================================================
// VectorSuite (vector operations)
//==============================================================================

TEST(VectorSuite, Size)
{
    std::cout << "Running VectorSuite.Size" << std::endl;
    std::vector<int> v = {1, 2, 3};
    EXPECT_EQ(v.size(), 3);
}

TEST(VectorSuite, PushBack)
{
    std::cout << "Running VectorSuite.PushBack" << std::endl;
    std::vector<int> v;
    v.push_back(42);
    EXPECT_EQ(v.size(), 1);
    EXPECT_EQ(v[0], 42);
}

TEST(VectorSuite, Clear)
{
    std::cout << "Running VectorSuite.Clear" << std::endl;
    std::vector<int> v = {1, 2, 3};
    v.clear();
    EXPECT_TRUE(v.empty());
}

//==============================================================================
// SkipSuite (a test that skips itself)
//==============================================================================

TEST(SkipSuite, MissingDevice)
{
    std::cout << "Running SkipSuite.MissingDevice" << std::endl;
    GTEST_SKIP() << "No device on this machine, skipping";
}

//==============================================================================
// SkipManySuite (two tests that skip themselves)
//==============================================================================

TEST(SkipManySuite, MissingDevice)
{
    std::cout << "Running SkipManySuite.MissingDevice" << std::endl;
    GTEST_SKIP() << "No device on this machine, skipping";
}

TEST(SkipManySuite, MissingNetwork)
{
    std::cout << "Running SkipManySuite.MissingNetwork" << std::endl;
    GTEST_SKIP() << "No network on this machine, skipping";
}

//==============================================================================
// SetupSuite (--fail-suite-setup and --fail-suite-teardown fail its suite hooks)
//==============================================================================

class SetupSuite : public ::testing::Test
{
protected:
    static void SetUpTestSuite()
    {
        if (g_fail_suite_setup) FAIL() << "Suite setup failed";
    }

    static void TearDownTestSuite()
    {
        if (g_fail_suite_teardown) FAIL() << "Suite teardown failed";
    }
};

TEST_F(SetupSuite, NeedsSetup)
{
    std::cout << "Running SetupSuite.NeedsSetup" << std::endl;
    SUCCEED();
}

//==============================================================================
// DeathSuite (a death test, and a style check for --expect-fast-style)
//==============================================================================

TEST(DeathSuite, Exit)
{
    std::cout << "Running DeathSuite.Exit" << std::endl;
    if (g_expect_fast_style)
    {
        EXPECT_EQ(GTEST_FLAG_GET(death_test_style), "fast");
    }
    EXPECT_EXIT(std::exit(3), ::testing::ExitedWithCode(3), "");
}
