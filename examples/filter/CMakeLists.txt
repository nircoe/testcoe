cmake_minimum_required(VERSION 3.22)
project(testcoe_filter_example LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# CMake 3.24 and newer warn about URL downloads without this policy
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    include(FetchContent)
    FetchContent_Declare(
        testcoe
        # Use one of the two options below, not both.
        # Option 1: the release archive
        URL https://github.com/nircoe/testcoe/archive/refs/tags/v0.4.0.tar.gz
        # Option 2: git clone. Delete the URL line above and uncomment the next two lines
        # GIT_REPOSITORY https://github.com/nircoe/testcoe.git
        # GIT_TAG v0.4.0
    )

    set(TESTCOE_BUILD_EXAMPLES OFF CACHE BOOL "Disable testcoe examples" FORCE)
    set(TESTCOE_BUILD_TESTS OFF CACHE BOOL "Disable testcoe tests" FORCE)

    FetchContent_MakeAvailable(testcoe)
endif()
# testcoe already brings GTest, no need to find or fetch it.

add_executable(filter_example
    main.cpp
    test_suites.cpp
)

testcoe_enable_static_mingw_runtime(filter_example)

target_link_libraries(filter_example
    PRIVATE
        testcoe
)

add_custom_target(run_filter_example
    COMMAND filter_example --all
    DEPENDS filter_example
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_custom_target(run_filter_example_help
    COMMAND filter_example --help
    DEPENDS filter_example
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

foreach(suite MathSuite StringSuite VectorSuite SkipSuite SkipManySuite)
    add_custom_target(run_filter_example_suite_${suite}
        COMMAND filter_example --suite=${suite}
        DEPENDS filter_example
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    )
endforeach()

add_custom_target(run_filter_example_test_math_addition
    COMMAND filter_example --test=MathSuite.Addition
    DEPENDS filter_example
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_custom_target(run_filter_example_test_string_length
    COMMAND filter_example --test=StringSuite.Length
    DEPENDS filter_example
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
