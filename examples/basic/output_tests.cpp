#include <gtest/gtest.h>
#include <cstdio>
#if __has_include(<print>)
    #include <print>
#endif

TEST(OutputTest, PrintsToStdoutAndStderr)
{
    std::printf("testcoe-printf-marker\n");
#ifdef __cpp_lib_print
    std::println("testcoe-std-print-marker");
#endif
    std::fprintf(stderr, "testcoe-stderr-marker\n");
}
