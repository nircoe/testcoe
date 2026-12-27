cmake_minimum_required(VERSION 3.22)


add_executable(testcoe_tests
    examples_integration_tests.cpp
)

testcoe_enable_static_mingw_runtime(testcoe_tests)

# Link ONLY with Google Test, the tests run the examples as separate processes
target_link_libraries(testcoe_tests
    PRIVATE
        gtest_main
        gtest
)

# forkpty lives in libutil on Linux (libc on macOS)
if(UNIX AND NOT APPLE)
    target_link_libraries(testcoe_tests
        PRIVATE
            util
    )
endif()

add_dependencies(testcoe_tests api_example basic_example crash_example default_main_example filter_example)

target_compile_definitions(testcoe_tests
    PRIVATE
        TESTCOE_TEST_EXPECT_SOURCE_LOCATIONS=${TESTCOE_STACKTRACE_BACKEND_STD}
        TESTCOE_TEST_EXPECT_FUNCTION_NAMES=$<NOT:${TESTCOE_STACKTRACE_BACKEND_NONE}>
        TESTCOE_API_EXAMPLE_PATH="$<TARGET_FILE:api_example>"
        TESTCOE_BASIC_EXAMPLE_PATH="$<TARGET_FILE:basic_example>"
        TESTCOE_CRASH_EXAMPLE_PATH="$<TARGET_FILE:crash_example>"
        TESTCOE_DEFAULT_MAIN_EXAMPLE_PATH="$<TARGET_FILE:default_main_example>"
        TESTCOE_FILTER_EXAMPLE_PATH="$<TARGET_FILE:filter_example>"
        TESTCOE_CTEST_PATH="${CMAKE_CTEST_COMMAND}"
        TESTCOE_DEFAULT_MAIN_EXAMPLE_BINARY_DIR="$<TARGET_PROPERTY:default_main_example,BINARY_DIR>"
        TESTCOE_TEST_CONFIG="$<CONFIG>"
)

testcoe_enable_strict_warnings(testcoe_tests)
