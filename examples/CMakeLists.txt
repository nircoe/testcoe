cmake_minimum_required(VERSION 3.22)
project(testcoe_examples LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# CMake 3.24 and newer warn about URL downloads without this policy
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

if(NOT TARGET testcoe)
    message(STATUS "[testcoe] Building examples standalone - fetching testcoe")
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

add_subdirectory(api)
add_subdirectory(basic)
add_subdirectory(crash)
add_subdirectory(default_main)
add_subdirectory(filter)

add_custom_target(build_all_examples
    DEPENDS
        api_example
        basic_example
        crash_example
        default_main_example
        filter_example
)

# Only the examples that don't crash
add_custom_target(run_all_examples
    DEPENDS
        run_default_main_example
        run_filter_example
)
