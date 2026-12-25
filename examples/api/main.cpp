#include <testcoe.hpp>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
    // Runs one call and prints whether it threw, so the output shows each guard firing
    template <typename call_type>
    void check_throws(const std::string &label, call_type call)
    {
        try
        {
            call();
            std::cout << label << ": did not throw" << std::endl;
        }
        catch (const std::exception &e)
        {
            std::cout << label << ": threw \"" << e.what() << "\"" << std::endl;
        }
    }
} // namespace

int main(int argc, char **argv)
{
    std::cout << "==================================================" << std::endl;
    std::cout << "  testcoe API Misuse Example" << std::endl;
    std::cout << "==================================================" << std::endl;
    std::cout << std::endl;
    std::cout << "This example registers no tests. It calls the testcoe API the wrong way" << std::endl;
    std::cout << "and prints how each call is rejected." << std::endl;
    std::cout << std::endl;

    std::cout << "is_initialized: " << std::boolalpha << testcoe::is_initialized() << std::endl;

    check_throws("run before init", [] { testcoe::run(); });
    check_throws("run(filter) before init", [] { testcoe::run("*"); });
    check_throws("run_suite before init", [] { testcoe::run_suite("Suite"); });
    check_throws("run_test before init", [] { testcoe::run_test("Suite", "Test"); });
    check_throws("init with null arguments", [] { testcoe::init(nullptr, nullptr); });
    check_throws("init with a null argv", [&argc] { testcoe::init(&argc, nullptr); });
    const int null_argv_result = testcoe::run_main(argc, nullptr);
    std::cout << "run_main with a null argv returned " << null_argv_result << std::endl;

    testcoe::init();
    std::cout << "is_initialized: " << testcoe::is_initialized() << std::endl;

    // Both are ignored once testcoe is initialized
    testcoe::init();
    testcoe::init(&argc, argv);

    check_throws("run with an empty filter", [] { testcoe::run(""); });
    check_throws("run_suite with an empty suite", [] { testcoe::run_suite(""); });
    check_throws("run_test with an empty suite", [] { testcoe::run_test("", "Test"); });
    check_throws("run_test with an empty test", [] { testcoe::run_test("Suite", ""); });
    const int after_init_result = testcoe::run_main(argc, argv);
    std::cout << "run_main after init returned " << after_init_result << std::endl;

    return testcoe::run();
}
