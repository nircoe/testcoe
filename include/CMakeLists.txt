add_library(testcoe_headers INTERFACE)
target_include_directories(testcoe_headers
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(testcoe_headers
    INTERFACE
        cxx_std_23
)
