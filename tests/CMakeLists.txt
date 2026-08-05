# Each test file becomes its own executable. Separate binaries keep failures
# isolated (a crash in the parser tests does not take the solver tests with it)
# and let ctest run them in parallel with `ctest -j`.
set(MINISPICE_TEST_SOURCES
  test_matrix.cpp
  test_solver.cpp
  test_devices.cpp
  test_parser.cpp
  test_dc_analysis.cpp
)

foreach(test_source IN LISTS MINISPICE_TEST_SOURCES)
  # test_matrix.cpp -> test_matrix
  get_filename_component(test_name ${test_source} NAME_WE)

  add_executable(${test_name} ${test_source} TestFramework.cpp)
  target_include_directories(${test_name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(${test_name} PRIVATE minispice_core minispice_warnings)

  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
