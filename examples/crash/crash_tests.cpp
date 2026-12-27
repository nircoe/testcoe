#include <gtest/gtest.h>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#if defined(__linux__) || defined(__APPLE__)
    #include <signal.h>
#endif

#if defined(__GNUC__) || defined(__clang__)
    #define TESTCOE_CRASH_NOINLINE [[gnu::noinline]]
#elif defined(_MSC_VER)
    #define TESTCOE_CRASH_NOINLINE __declspec(noinline)
#else
    #define TESTCOE_CRASH_NOINLINE
#endif

class CrashTests : public ::testing::Test
{
};

//==============================================================================
// Segmentation Fault Test
//==============================================================================

// Named, non-inlined, externally-linked so the crash backend can resolve a symbol for it
TESTCOE_CRASH_NOINLINE void testcoe_crash_example_null_write()
{
    // Both the pointer and the write are volatile, or GCC -O2 sees a known null write and drops the call
    volatile int *volatile null_ptr = nullptr;
    *null_ptr = 42; // testcoe-crash-site
}

TEST(CrashTests, SegmentationFault)
{
    std::cout << "This test will cause a segmentation fault by dereferencing a null pointer." << std::endl;
    std::printf("testcoe-crash-printf-marker\n");

    testcoe_crash_example_null_write();

    FAIL() << "Test did not crash as expected";
}

//==============================================================================
// Divide By Zero Test
//==============================================================================

TEST(CrashTests, DivideByZero)
{
    std::cout << "This test will cause a floating point exception by dividing by zero." << std::endl;

    volatile int zero = 0;
    volatile int result = 10 / zero;

    FAIL() << "Test did not crash as expected";
}

//==============================================================================
// Abort Test
//==============================================================================

TEST(CrashTests, Abort)
{
    std::cout << "This test will cause a program abort." << std::endl;

    std::abort();

    FAIL() << "Test did not crash as expected";
}

//==============================================================================
// Raised Signal Tests
//==============================================================================

// raise() instead of a real fault, because integer division by zero doesn't trap on every CPU
TEST(CrashTests, RaiseSigfpe)
{
    std::cout << "This test will raise SIGFPE." << std::endl;

    std::raise(SIGFPE);

    FAIL() << "Test did not crash as expected";
}

TEST(CrashTests, RaiseSigill)
{
    std::cout << "This test will raise SIGILL." << std::endl;

    std::raise(SIGILL);

    FAIL() << "Test did not crash as expected";
}

TEST(CrashTests, RaiseSigterm)
{
    std::cout << "This test will raise SIGTERM." << std::endl;

    std::raise(SIGTERM);

    FAIL() << "Test did not crash as expected";
}

TEST(CrashTests, RaiseSigint)
{
    std::cout << "This test will raise SIGINT." << std::endl;

    std::raise(SIGINT);

    FAIL() << "Test did not crash as expected";
}

//==============================================================================
// Heap Corruption Test
//==============================================================================

// free() aborts while it holds the heap lock, so a crash report that allocates can't finish
TEST(CrashTests, HeapCorruption)
{
    std::cout << "This test will corrupt the heap while a second thread is running." << std::endl;

#if defined(__linux__) || defined(__APPLE__)
    // An own handler plus a blocked and waiting SIGALRM, as left by code that uses the timer
    std::signal(SIGALRM, [](int) { });
    sigset_t alarm_only;
    sigemptyset(&alarm_only);
    sigaddset(&alarm_only, SIGALRM);
    pthread_sigmask(SIG_BLOCK, &alarm_only, nullptr);
    std::raise(SIGALRM);
#endif

    // glibc only takes the heap lock once there is a second thread. Started after the block, so it can't
    // take the alarm.
    std::thread(
        []
        {
            while (true)
                std::this_thread::sleep_for(std::chrono::seconds(1));
        })
        .detach();

    constexpr std::size_t BLOCK_SIZE = 5000;
    char *first = static_cast<char *>(std::malloc(BLOCK_SIZE));
    char *second = static_cast<char *>(std::malloc(BLOCK_SIZE));

    // A byte loop through volatile, because a fortified memset aborts before the heap lock is taken
    volatile char *bytes = first;
    for (std::size_t i = 0; i < BLOCK_SIZE + 16; ++i)
        bytes[i] = 0x41;

    std::free(second);
    std::free(first);

    FAIL() << "Test did not crash as expected";
}

//==============================================================================
// Death Test (regression test for testcoe/gtest death-test signal handler collision)
//==============================================================================

// Must pass cleanly, unlike the other tests here.
// gtest's EXPECT_DEATH handles the abort, so testcoe must stay out of its way. Never skipped.
TEST(CrashTests, AbortDeathTest)
{
    EXPECT_DEATH(std::abort(), "");
}

// Threadsafe style runs the binary again as the child, which testcoe::init() must let through. The child
// leaves with exit() because abort() would drop its coverage counts.
TEST(CrashTests, ExitDeathTest)
{
    const std::string old_style = GTEST_FLAG_GET(death_test_style);
    GTEST_FLAG_SET(death_test_style, "threadsafe");

    EXPECT_EXIT(std::exit(3), ::testing::ExitedWithCode(3), "");

    GTEST_FLAG_SET(death_test_style, old_style);
}

// The death test child must run only DeathFilterTests.ExitDeathTest. If it runs this one too, it exits with 4.
TEST(DeathFilterTests, StaysOutOfDeathTestChild)
{
    if (!GTEST_FLAG_GET(internal_run_death_test).empty()) std::_Exit(4);
}

TEST(DeathFilterTests, ExitDeathTest)
{
    const std::string old_style = GTEST_FLAG_GET(death_test_style);
    GTEST_FLAG_SET(death_test_style, "threadsafe");

    EXPECT_EXIT(std::exit(3), ::testing::ExitedWithCode(3), "");

    GTEST_FLAG_SET(death_test_style, old_style);
}

//==============================================================================
// Stack Overflow Test
//==============================================================================

void infinite_recursion(int depth)
{
    char buffer[1024] = {0};

    if (depth % 100 == 0)
    {
        std::cout << "Recursion depth: " << depth << std::endl;
    }

    infinite_recursion(depth + 1);
}

TEST(CrashTests, StackOverflow)
{
    std::cout << "This test will cause a stack overflow through infinite recursion." << std::endl;

    GTEST_SKIP() << "Skipping intentional crash test";

    infinite_recursion(1);

    FAIL() << "Test did not crash as expected";
}

//==============================================================================
// Out of Bounds Access Test
//==============================================================================

TEST(CrashTests, OutOfBounds)
{
    std::cout << "This test will cause an out-of-bounds access." << std::endl;

    GTEST_SKIP() << "Skipping intentional crash test";

    std::vector<int> v(5);
    std::cout << "Vector size: " << v.size() << std::endl;

    v.at(10) = 42;

    FAIL() << "Test did not crash as expected";
}

//==============================================================================
// Stream Redirection Test
//==============================================================================

TEST(CrashTests, StreamRedirection)
{
    std::cout << "This test will demonstrate stream redirection during a crash." << std::endl;

    GTEST_SKIP() << "Skipping intentional crash test";

    std::stringstream buffer;
    std::streambuf *old_buf = std::cout.rdbuf(buffer.rdbuf());

    std::cout << "This should be captured in the buffer" << std::endl;

    int *null_ptr = nullptr;
    *null_ptr = 42;

    std::cout.rdbuf(old_buf);
    std::cout << "Buffer contained: " << buffer.str() << std::endl;
    FAIL() << "Test did not crash as expected";
}

//==============================================================================
// Non-crashing Tests
//==============================================================================

class BasicTests : public ::testing::Test
{
};

TEST(BasicTests, Addition)
{
    EXPECT_EQ(2 + 2, 4);
}

TEST(BasicTests, Subtraction)
{
    EXPECT_EQ(5 - 3, 2);
}
