#include <testcoe.hpp>
#include <iostream>
#include <string>

namespace
{
    void print_result(const std::string &label, int result)
    {
        std::cout << label << " returned " << result << std::endl;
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

    print_result("run before init", testcoe::run());
    print_result("run(filter) before init", testcoe::run("*"));
    print_result("run_suite before init", testcoe::run_suite("Suite"));
    print_result("run_test before init", testcoe::run_test("Suite", "Test"));

    testcoe::init(nullptr, nullptr);
    std::cout << "after init with null arguments: " << testcoe::is_initialized() << std::endl;
    testcoe::init(&argc, nullptr);
    std::cout << "after init with a null argv: " << testcoe::is_initialized() << std::endl;
    print_result("run_main with a null argv", testcoe::run_main(argc, nullptr));

    testcoe::init();
    std::cout << "is_initialized: " << testcoe::is_initialized() << std::endl;

    // Both are ignored once testcoe is initialized
    testcoe::init();
    testcoe::init(&argc, argv);

    print_result("run with an empty filter", testcoe::run(""));
    print_result("run_suite with an empty suite", testcoe::run_suite(""));
    print_result("run_test with an empty suite", testcoe::run_test("", "Test"));
    print_result("run_test with an empty test", testcoe::run_test("Suite", ""));
    print_result("run_main after init", testcoe::run_main(argc, argv));

    return testcoe::run();
}
