add_executable(calc_tests test_calc.cc)
target_link_libraries(calc_tests PRIVATE calc::calc calc_dev_flags)
target_compile_definitions(calc_tests PRIVATE
  CALC_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
add_test(NAME calc.unit COMMAND calc_tests)

# The header must compile on its own, and twice in the same program.
add_executable(calc_header_check header_check_a.cc header_check_b.cc)
target_link_libraries(calc_header_check PRIVATE calc::calc calc_dev_flags)
add_test(NAME calc.header_self_contained COMMAND calc_header_check)

if(CALC_BUILD_EXAMPLES)
  add_test(NAME calc.example.basic_usage
           COMMAND calc_basic_usage ${CMAKE_CURRENT_SOURCE_DIR}/data/road.calc)
  set_tests_properties(calc.example.basic_usage PROPERTIES
    PASS_REGULAR_EXPRESSION "segment 4: L = 10, K = 0")

  add_test(NAME calc.example.calculator
           COMMAND ${CMAKE_COMMAND}
                   -DEXE=$<TARGET_FILE:calc_calculator>
                   -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/data/repl_input.txt
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/run_with_stdin.cmake)
  set_tests_properties(calc.example.calculator PROPERTIES
    PASS_REGULAR_EXPRESSION "> 2\n> 2\n> 3.14159\n> 6.28319\n")
endif()

# ---------------------------------------------------------------------------
# Full test battery: one executable, one CTest entry per suite
#   calc_suite --list        lists every test
#   calc_suite api files     runs only the named suites
# ---------------------------------------------------------------------------
set(CALC_SUITES api language errors files functions types fuzz)
add_executable(calc_suite
  suite/suite_main.cc
  suite/test_api.cc
  suite/test_language.cc
  suite/test_errors.cc
  suite/test_files.cc
  suite/test_functions.cc
  suite/test_types.cc
  suite/test_fuzz.cc)
target_link_libraries(calc_suite PRIVATE calc::calc calc_dev_flags)
target_compile_definitions(calc_suite PRIVATE
  CALC_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
  CALC_TEST_TMP_DIR="${CMAKE_CURRENT_BINARY_DIR}/tmp")
find_package(Threads REQUIRED)
target_link_libraries(calc_suite PRIVATE Threads::Threads)
foreach(suite IN LISTS CALC_SUITES)
  add_test(NAME calc.suite.${suite} COMMAND calc_suite ${suite})
endforeach()
set_tests_properties(calc.suite.fuzz PROPERTIES TIMEOUT 600)
