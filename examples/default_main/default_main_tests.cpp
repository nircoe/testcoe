#include <testcoe.hpp>
#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

TESTCOE_DESCRIBE_SUITE(GreetingTests, "Builds greeting messages");
TESTCOE_DESCRIBE_SUITE(NumberTests, "Checks even numbers");
TESTCOE_DESCRIBE_SUITE(LengthTests, "Checks greeting lengths");
TESTCOE_DESCRIBE_SUITE(SizeTests, "Checks empty containers");

class device_environment : public ::testing::Environment
{
public:
    void SetUp() override
    {
        if (std::getenv("DEFAULT_MAIN_NO_DEVICE")) GTEST_SKIP() << "No device on this machine";
    }
};

// GoogleTest owns and deletes it
[[maybe_unused]] static ::testing::Environment *const g_device_environment =
    ::testing::AddGlobalTestEnvironment(new device_environment());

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

// The prefix is another suite's name, --help still has to show LengthTests' own description
class LengthTests : public ::testing::TestWithParam<std::string>
{
};

TEST_P(LengthTests, IsShort)
{
    EXPECT_LT(GetParam().size(), 10u);
}

INSTANTIATE_TEST_SUITE_P(GreetingTests, LengthTests, ::testing::Values("Hi", "Hello"));

template <typename container_type>
class SizeTests : public ::testing::Test
{
};

using container_types = ::testing::Types<std::string, std::vector<int>>;
TYPED_TEST_SUITE(SizeTests, container_types);

TYPED_TEST(SizeTests, StartsEmpty)
{
    EXPECT_TRUE(TypeParam().empty());
}

// The child must run only ExitDeathTest. If it runs this test too, the wrong exit code fails ExitDeathTest.
TEST(ChildFilterTests, StaysOutOfDeathTestChild)
{
    if (!GTEST_FLAG_GET(internal_run_death_test).empty()) std::_Exit(4);
}

TEST(ChildFilterTests, ExitDeathTest)
{
    EXPECT_EXIT(std::exit(3), ::testing::ExitedWithCode(3), "");
}

TEST(SkipTests, NeedsAudioDevice)
{
    GTEST_SKIP() << "No audio device";
}

// A threadsafe child runs the test again, so it has its own holder thread. A fast child has only the thread that
// forked, and nothing there releases the lock.
TEST(DeathStyleTests, ChildHasOtherThreads)
{
    std::timed_mutex mutex;
    std::atomic<bool> locked = false;
    std::atomic<bool> release = false;
    std::thread holder(
        [&]
        {
            const std::scoped_lock lock(mutex);
            locked = true;
            while (!release)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
        });
    while (!locked)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));

    EXPECT_EXIT(
        {
            release = true;
            std::exit(mutex.try_lock_for(std::chrono::seconds(5)) ? 0 : 1);
        },
        ::testing::ExitedWithCode(0), "");

    release = true;
    holder.join();
}

TEST(DeathStyleTests, MatchesExpectedStyle)
{
    if (const char *expected = std::getenv("DEFAULT_MAIN_EXPECT_DEATH_STYLE"))
    {
        EXPECT_EQ(GTEST_FLAG_GET(death_test_style), expected);
    }
}

class DISABLED_OddTests : public ::testing::TestWithParam<int>
{
};

TEST_P(DISABLED_OddTests, IsOdd)
{
    EXPECT_EQ(GetParam() % 2, 1);
}

INSTANTIATE_TEST_SUITE_P(Numbers, DISABLED_OddTests, ::testing::Values(1, 3));
