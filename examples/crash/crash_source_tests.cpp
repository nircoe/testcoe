#include <gtest/gtest.h>
#include <iostream>

#if defined(__GNUC__) || defined(__clang__)
    #define TESTCOE_CRASH_NOINLINE [[gnu::noinline]]
#elif defined(_MSC_VER)
    #define TESTCOE_CRASH_NOINLINE __declspec(noinline)
#else
    #define TESTCOE_CRASH_NOINLINE
#endif

// These tests crash on purpose with a wrong file name or line in the debug info, so the stack trace can't
// print a source snippet. Each #line renames everything after it, so the order here is required: the short
// file case uses __FILE__ (the real absolute path) and must come before the missing file case renames it.

//==============================================================================
// Source File Shorter Than The Crash Line
//==============================================================================

#line 99999 __FILE__
TESTCOE_CRASH_NOINLINE void testcoe_crash_example_short_file_write()
{
    volatile int *volatile null_ptr = nullptr;
    *null_ptr = 42;
}

TEST(CrashTests, ShortSourceFile)
{
    std::cout << "This test will crash on a line past the end of its source file." << std::endl;

    testcoe_crash_example_short_file_write();

    FAIL() << "Test did not crash as expected";
}

//==============================================================================
// Source File Missing
//==============================================================================

#line 1 "/no/such/file.cpp"
TESTCOE_CRASH_NOINLINE void testcoe_crash_example_missing_file_write()
{
    volatile int *volatile null_ptr = nullptr;
    *null_ptr = 42;
}

TEST(CrashTests, MissingSourceFile)
{
    std::cout << "This test will crash in a source file that doesn't exist." << std::endl;

    testcoe_crash_example_missing_file_write();

    FAIL() << "Test did not crash as expected";
}
