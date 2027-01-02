add_library(testcoe_core STATIC
    testcoe/grid_listener.cpp
    testcoe/signal_handler.cpp
    testcoe/stack_trace.cpp
    testcoe/utils/env.cpp
    testcoe/utils/terminal.cpp
    testcoe.cpp
)

target_link_libraries(testcoe_core
    PUBLIC
        gtest
        testcoe_headers
        ${TESTCOE_STACKTRACE_LIBS}
)

target_include_directories(testcoe_core
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${TESTCOE_CONFIG_DIR}
)

testcoe_enable_strict_warnings(testcoe_core)

# main() has its own library, so it comes after the project's libraries on the link line and theirs wins
add_library(testcoe_main STATIC testcoe/main.cpp)

target_link_libraries(testcoe_main
    PUBLIC
        testcoe_core
)

testcoe_enable_strict_warnings(testcoe_main)

add_library(testcoe INTERFACE)

target_link_libraries(testcoe
    INTERFACE
        testcoe_main
)

if(TESTCOE_BUILD_TESTS AND TESTCOE_BUILD_EXAMPLES)
    target_compile_definitions(testcoe_core
        PRIVATE
            TESTCOE_ENABLE_TEST_HOOKS
    )
endif()

if(TESTCOE_STACKTRACE_BACKEND STREQUAL "execinfo")
    target_link_options(testcoe_core INTERFACE -rdynamic)
endif()
