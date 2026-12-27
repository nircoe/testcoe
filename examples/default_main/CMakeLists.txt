cmake_minimum_required(VERSION 3.22)
project(testcoe_default_main_example LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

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

add_executable(default_main_example
    default_main_tests.cpp
)

testcoe_enable_static_mingw_runtime(default_main_example)

target_link_libraries(default_main_example
    PRIVATE
        testcoe
)

enable_testing()
testcoe_discover_tests(default_main_example)

add_custom_target(run_default_main_example
    COMMAND default_main_example
    DEPENDS default_main_example
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
