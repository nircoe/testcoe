function(testcoe_fetch_googletest)
    if(TARGET gtest)
        message(STATUS "[testcoe] googletest already available, skipping fetch")
        return()
    endif()

    message(STATUS "[testcoe] Fetching googletest from source...")

    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

    # CMake 3.24 and newer warn about URL downloads without this policy
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()

    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/releases/download/v1.16.0/googletest-1.16.0.tar.gz
        URL_HASH SHA256=78c676fc63881529bf97bf9d45948d905a66833fbfa5318ea2cd7478cb98f399
    )
    FetchContent_MakeAvailable(googletest)
endfunction()
