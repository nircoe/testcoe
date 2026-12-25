add_library(testcoe STATIC
    testcoe/grid_listener.cpp
    testcoe/main.cpp
    testcoe/signal_handler.cpp
    testcoe/stack_trace.cpp
    testcoe/terminal_utils.cpp
    testcoe.cpp
)

# A unity build would merge main() with run_main() and clash with a project's own main()
set_source_files_properties(testcoe/main.cpp
    PROPERTIES
        SKIP_UNITY_BUILD_INCLUSION ON
)

target_link_libraries(testcoe
    PUBLIC
        gtest
        testcoe_headers
        ${TESTCOE_STACKTRACE_LIBS}
)

target_include_directories(testcoe
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${TESTCOE_CONFIG_DIR}
)

testcoe_enable_strict_warnings(testcoe)

if(TESTCOE_BUILD_TESTS AND TESTCOE_BUILD_EXAMPLES)
    target_compile_definitions(testcoe
        PRIVATE
            TESTCOE_ENABLE_TEST_HOOKS
    )
endif()

if(TESTCOE_STACKTRACE_BACKEND STREQUAL "execinfo")
    target_link_options(testcoe INTERFACE -rdynamic)
endif()

install(
    TARGETS testcoe
    EXPORT testcoe_targets
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
    INCLUDES DESTINATION include
)
