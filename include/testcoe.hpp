#pragma once

#include <testcoe/grid_listener.hpp>
#include <testcoe/signal_handler.hpp>
#include <testcoe/terminal_utils.hpp>
#include <string>

namespace testcoe
{
    void init();
    void init(int *argc, char **argv);

    bool is_initialized();

    int run();
    int run(const std::string &test_filter);
    int run_suite(const std::string &suite_name);
    int run_test(const std::string &suite_name, const std::string &test_name);

    int run_main(int argc, char **argv);
    bool describe_suite(std::string suite_name, std::string description);
} // namespace testcoe

#define TESTCOE_DESCRIBE_SUITE(suite, description)                                                                     \
    [[maybe_unused]] static const bool testcoe_described_##suite = ::testcoe::describe_suite(#suite, description)
