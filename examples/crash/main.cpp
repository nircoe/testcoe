#include <testcoe.hpp>
#include <iostream>
#include <string>

int main(int argc, char **argv)
{
    std::cout << "==================================================" << std::endl;
    std::cout << "  testcoe Crash Handling Example" << std::endl;
    std::cout << "==================================================" << std::endl;
    std::cout << std::endl;
    std::cout << "This example demonstrates testcoe's crash handling capabilities." << std::endl;
    std::cout << "When a test crashes, testcoe will:" << std::endl;
    std::cout << "  - Display the type of signal that occurred" << std::endl;
    std::cout << "  - Show a detailed stack trace" << std::endl;
    std::cout << "  - Provide helpful debugging information" << std::endl;
    std::cout << std::endl;
    std::cout << "IMPORTANT: By default, all crash tests are skipped." << std::endl;
    std::cout << "To run one, pass --run-segfault, --run-abort, --run-divbyzero," << std::endl;
    std::cout << "--run-sigfpe, --run-sigill, --run-sigterm, --run-sigint," << std::endl;
    std::cout << "--run-short-source, --run-missing-source, --run-joined-source," << std::endl;
    std::cout << "--run-heap-corruption, --run-crash-suite, --run-death-test," << std::endl;
    std::cout << "--run-exit-death-test or --run-death-suite" << std::endl;
    std::cout << std::endl;

    testcoe::init(&argc, argv);

    if (argc > 1)
    {
        std::string arg = argv[1];

        if (arg == "--run-segfault")
        {
            std::cout << "Running only the segmentation fault test..." << std::endl;
            return testcoe::run_test("CrashTests", "SegmentationFault");
        }
        else if (arg == "--run-abort")
        {
            std::cout << "Running only the abort test..." << std::endl;
            return testcoe::run_test("CrashTests", "Abort");
        }
        else if (arg == "--run-divbyzero")
        {
            std::cout << "Running only the divide by zero test..." << std::endl;
            return testcoe::run_test("CrashTests", "DivideByZero");
        }
        else if (arg == "--run-sigfpe")
        {
            std::cout << "Running only the raised SIGFPE test..." << std::endl;
            return testcoe::run_test("CrashTests", "RaiseSigfpe");
        }
        else if (arg == "--run-sigill")
        {
            std::cout << "Running only the raised SIGILL test..." << std::endl;
            return testcoe::run_test("CrashTests", "RaiseSigill");
        }
        else if (arg == "--run-sigterm")
        {
            std::cout << "Running only the raised SIGTERM test..." << std::endl;
            return testcoe::run_test("CrashTests", "RaiseSigterm");
        }
        else if (arg == "--run-sigint")
        {
            std::cout << "Running only the raised SIGINT test..." << std::endl;
            return testcoe::run_test("CrashTests", "RaiseSigint");
        }
        else if (arg == "--run-short-source")
        {
            std::cout << "Running only the short source file test..." << std::endl;
            return testcoe::run_test("CrashTests", "ShortSourceFile");
        }
        else if (arg == "--run-missing-source")
        {
            std::cout << "Running only the missing source file test..." << std::endl;
            return testcoe::run_test("CrashTests", "MissingSourceFile");
        }
        else if (arg == "--run-joined-source")
        {
            std::cout << "Running only the joined source path test..." << std::endl;
            return testcoe::run_test("CrashTests", "JoinedSourcePath");
        }
        else if (arg == "--run-heap-corruption")
        {
            std::cout << "Running only the heap corruption test..." << std::endl;
            return testcoe::run_test("CrashTests", "HeapCorruption");
        }
        else if (arg == "--run-crash-suite")
        {
            std::cout << "Running only the crash test suite..." << std::endl;
            return testcoe::run_suite("CrashTests");
        }
        else if (arg == "--run-death-test")
        {
            std::cout << "Running only the EXPECT_DEATH regression test..." << std::endl;
            return testcoe::run_test("CrashTests", "AbortDeathTest");
        }
        else if (arg == "--run-exit-death-test")
        {
            std::cout << "Running only the threadsafe EXPECT_EXIT test..." << std::endl;
            return testcoe::run_test("CrashTests", "ExitDeathTest");
        }
        else if (arg == "--run-death-suite")
        {
            std::cout << "Running only the death filter suite..." << std::endl;
            return testcoe::run_suite("DeathFilterTests");
        }
    }

    return testcoe::run("-CrashTests.*");
}
