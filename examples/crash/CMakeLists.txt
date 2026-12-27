cmake_minimum_required(VERSION 3.22)
project(testcoe_crash_handling_example LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT MSVC)
    add_compile_options(-fno-omit-frame-pointer)
endif()

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    include(FetchContent)
    FetchContent_Declare(
        testcoe
        GIT_REPOSITORY https://github.com/nircoe/testcoe.git
        GIT_TAG v0.3.0
        GIT_SHALLOW TRUE
    )

    set(TESTCOE_BUILD_EXAMPLES OFF CACHE BOOL "Disable testcoe examples" FORCE)
    set(TESTCOE_BUILD_TESTS OFF CACHE BOOL "Disable testcoe tests" FORCE)

    FetchContent_MakeAvailable(testcoe)
endif()

# testcoe already brings GTest, no need to find or fetch it.

add_executable(crash_example
    main.cpp
    crash_tests.cpp
    crash_source_tests.cpp
)

# A path like the one some Clang builds end up with: <build dir>//<absolute source path>
set_source_files_properties(crash_source_tests.cpp
    PROPERTIES
        COMPILE_DEFINITIONS
            "TESTCOE_JOINED_SOURCE_PATH=\"/testcoe-joined-dir/${CMAKE_CURRENT_SOURCE_DIR}/crash_source_tests.cpp\""
)

testcoe_enable_static_mingw_runtime(crash_example)

target_link_libraries(crash_example
    PRIVATE
        testcoe
)

add_custom_target(run_crash_example
    COMMAND crash_example
    DEPENDS crash_example
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

function(testcoe_add_crash_test test_name flag)
    add_custom_target(run_crash_example_${test_name}
        COMMAND crash_example ${flag}
        DEPENDS crash_example
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    )
endfunction()

testcoe_add_crash_test(SegmentationFault --run-segfault)
testcoe_add_crash_test(DivideByZero --run-divbyzero)
testcoe_add_crash_test(Abort --run-abort)
testcoe_add_crash_test(RaiseSigfpe --run-sigfpe)
testcoe_add_crash_test(RaiseSigill --run-sigill)
testcoe_add_crash_test(RaiseSigterm --run-sigterm)
testcoe_add_crash_test(RaiseSigint --run-sigint)
testcoe_add_crash_test(ShortSourceFile --run-short-source)
testcoe_add_crash_test(MissingSourceFile --run-missing-source)
testcoe_add_crash_test(JoinedSourcePath --run-joined-source)
testcoe_add_crash_test(HeapCorruption --run-heap-corruption)
testcoe_add_crash_test(AbortDeathTest --run-death-test)
testcoe_add_crash_test(ExitDeathTest --run-exit-death-test)
