find_package(Doxygen 1.9.5 OPTIONAL_COMPONENTS dot)
if(DOXYGEN_DOT_FOUND)
  set(DOXYGEN_DOT_FOUND YES)
else()
  set(DOXYGEN_DOT_FOUND NO)
endif()
if(NOT DOXYGEN_FOUND)
  message(STATUS "calc: Doxygen not found, the 'docs' target is not available")
  return()
endif()

set(CALC_DOCS_OUTPUT_DIR "${PROJECT_SOURCE_DIR}/docs" CACHE PATH
    "Where the HTML documentation is written (docs/ is published by GitHub Pages)")

configure_file(Doxyfile.in ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile @ONLY)

add_custom_target(docs
  COMMAND ${CMAKE_COMMAND} -E rm -rf ${CALC_DOCS_OUTPUT_DIR}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${CALC_DOCS_OUTPUT_DIR}
  COMMAND Doxygen::doxygen ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
  COMMAND ${CMAKE_COMMAND} -E touch ${CALC_DOCS_OUTPUT_DIR}/.nojekyll
  WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
  COMMENT "Generating the HTML documentation in ${CALC_DOCS_OUTPUT_DIR}"
  VERBATIM)
