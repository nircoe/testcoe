cmake_minimum_required(VERSION 3.22)

execute_process(
    COMMAND ${TESTCOE_EMULATOR} "${TESTCOE_EXECUTABLE}" --list
    WORKING_DIRECTORY "${TESTCOE_WORKING_DIRECTORY}"
    TIMEOUT 60
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error_output
)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR
        "[testcoe] \"${TESTCOE_EXECUTABLE} --list\" failed: ${result}\n${output}${error_output}"
    )
endif()

set(command_prefix "")
foreach(part IN LISTS TESTCOE_EMULATOR)
    string(APPEND command_prefix " [==[${part}]==]")
endforeach()
string(APPEND command_prefix " [==[${TESTCOE_EXECUTABLE}]==]")

set(tests "")
string(REPLACE "\r" "" remaining "${output}\n")
# Read line by line, a CMake list would split or join names that hold ; [ or ]
while(NOT remaining STREQUAL "")
    string(FIND "${remaining}" "\n" line_end)
    string(SUBSTRING "${remaining}" 0 ${line_end} name)
    math(EXPR next_line "${line_end} + 1")
    string(SUBSTRING "${remaining}" ${next_line} -1 remaining)

    # SUITE.TEST. A typed test name generator can put any character after the first "/" of the suite.
    if(NOT name MATCHES "^[^] \t[./]+[./](.*\\.)?[^] \t.[]+$")
        continue()
    endif()

    string(APPEND tests
        "add_test([==[${name}]==]${command_prefix} [==[--test=${name}]==])\n"
        "set_tests_properties([==[${name}]==] PROPERTIES\n"
        "    WORKING_DIRECTORY [==[${TESTCOE_WORKING_DIRECTORY}]==]\n"
        "    SKIP_REGULAR_EXPRESSION [==[TESTS? SKIPPED\\. ALL THE REST PASSED]==]\n"
    )
    if(name MATCHES "(^|[./])DISABLED_")
        string(APPEND tests "    DISABLED TRUE\n")
    endif()
    string(APPEND tests ")\n")
endwhile()

if(tests STREQUAL "")
    message(FATAL_ERROR
        "[testcoe] \"${TESTCOE_EXECUTABLE} --list\" printed no test name. "
        "testcoe_discover_tests() needs a target that uses testcoe's main() or testcoe::run_main().\n"
        "${output}${error_output}"
    )
endif()

file(WRITE "${TESTCOE_OUTPUT_FILE}" "${tests}")
