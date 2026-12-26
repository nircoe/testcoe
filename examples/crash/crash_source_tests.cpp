#include <gtest/gtest.h>
#include <iostream>

#if defined(__GNUC__) || defined(__clang__)
    #define TESTCOE_CRASH_NOINLINE [[gnu::noinline]]
#elif defined(_MSC_VER)
    #define TESTCOE_CRASH_NOINLINE __declspec(noinline)
#else
    #define TESTCOE_CRASH_NOINLINE
#endif

// These tests crash on purpose with a wrong file name or line in the debug info. The first two leave the stack
// trace without a source snippet, the last one has a path that testcoe repairs.

//==============================================================================
// Source File Shorter Than The Crash Line
//==============================================================================

#line 99999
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

//==============================================================================
// Source Path Joined To The Build Directory
//==============================================================================

// CMake sets TESTCOE_JOINED_SOURCE_PATH to a made up directory joined with this file's path.
// The number in #line must be the real number of the line after it.
#line 62 TESTCOE_JOINED_SOURCE_PATH
TESTCOE_CRASH_NOINLINE void testcoe_crash_example_joined_path_write()
{
    volatile int *volatile null_ptr = nullptr;
    *null_ptr = 42; // testcoe-crash-site
}

TEST(CrashTests, JoinedSourcePath)
{
    std::cout << "This test will crash in a source file with a joined path." << std::endl;

    testcoe_crash_example_joined_path_write();

    FAIL() << "Test did not crash as expected";
}
