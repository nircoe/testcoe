#include <testcoe.hpp>

// Alone in this file, so the linker drops it when the project has its own main()
int main(int argc, char **argv)
{
    return testcoe::run_main(argc, argv);
}
