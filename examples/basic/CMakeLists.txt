cmake_minimum_required(VERSION 3.22)
project(testcoe_basic_example LANGUAGES CXX)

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

add_executable(basic_example
    main.cpp
    math_tests.cpp
    output_tests.cpp
    string_tests.cpp
    vector_tests.cpp
)

testcoe_enable_static_mingw_runtime(basic_example)

target_link_libraries(basic_example
    PRIVATE
        testcoe
)

if(MINGW AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 14)
    target_link_libraries(basic_example
        PRIVATE
            stdc++exp
    )
endif()

add_custom_target(run_basic_example
    COMMAND basic_example
    DEPENDS basic_example
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
