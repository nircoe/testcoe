#include <testcoe.hpp>
#include <gtest/gtest.h>
#include <cstdlib>
#include <string>

TESTCOE_DESCRIBE_SUITE(GreetingTests, "Builds greeting messages");
TESTCOE_DESCRIBE_SUITE(NumberTests, "Checks even numbers");

TEST(GreetingTests, SaysHello)
{
    EXPECT_EQ(std::string("Hello, ") + "testcoe", "Hello, testcoe");
}

TEST(GreetingTests, EmptyNameIsAllowed)
{
    EXPECT_EQ(std::string("Hello, ") + "", "Hello, ");
}

TEST(GreetingTests, DISABLED_AlwaysFails)
{
    FAIL() << "This test always fails";
}

class NumberTests : public ::testing::TestWithParam<int>
{
};

TEST_P(NumberTests, IsEven)
{
    EXPECT_EQ(GetParam() % 2, 0);
}

INSTANTIATE_TEST_SUITE_P(Numbers, NumberTests, ::testing::Values(2, 4, 6));

// The child must run only ExitDeathTest. If it runs this test too, the wrong exit code fails ExitDeathTest.
TEST(ChildFilterTests, StaysOutOfDeathTestChild)
{
    if (!GTEST_FLAG_GET(internal_run_death_test).empty()) std::_Exit(4);
}

TEST(ChildFilterTests, ExitDeathTest)
{
    const std::string old_style = GTEST_FLAG_GET(death_test_style);
    GTEST_FLAG_SET(death_test_style, "threadsafe");

    EXPECT_EXIT(std::exit(3), ::testing::ExitedWithCode(3), "");

    GTEST_FLAG_SET(death_test_style, old_style);
}
