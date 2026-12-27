function(testcoe_discover_tests target_name)
    get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    set(tests_file "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_testcoe_tests")
    if(multi_config)
        set(output_file "${tests_file}-$<CONFIG>.cmake")
        set(included_file "${tests_file}-\${CTEST_CONFIGURATION_TYPE}.cmake")
    else()
        set(output_file "${tests_file}.cmake")
        set(included_file "${output_file}")
    endif()

    add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            "-DTESTCOE_EXECUTABLE=$<TARGET_FILE:${target_name}>"
            "-DTESTCOE_EMULATOR=$<TARGET_PROPERTY:${target_name},CROSSCOMPILING_EMULATOR>"
            "-DTESTCOE_WORKING_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}"
            "-DTESTCOE_OUTPUT_FILE=${output_file}"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/discover_tests_script.cmake"
        VERBATIM
    )

    set(include_file "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_testcoe_include.cmake")
    file(WRITE "${include_file}"
        "if(EXISTS \"${included_file}\")\n"
        "    include(\"${included_file}\")\n"
        "else()\n"
        "    add_test(${target_name}_NOT_BUILT ${target_name}_NOT_BUILT)\n"
        "endif()\n"
    )
    set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${include_file}")
endfunction()
