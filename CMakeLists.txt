cmake_minimum_required(VERSION 3.21)

project(calc
  VERSION 6.0.0
  DESCRIPTION "Header-only C++20 run-time evaluator of simple symbolic expressions"
  HOMEPAGE_URL "https://github.com/ebertolazzi/calc"
  LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# ---------------------------------------------------------------------------
# Options (tests, examples and docs are on only when calc is the top project)
# ---------------------------------------------------------------------------
option(CALC_BUILD_TESTS     "Build the unit tests"                       ${PROJECT_IS_TOP_LEVEL})
option(CALC_BUILD_EXAMPLES  "Build the examples"                         ${PROJECT_IS_TOP_LEVEL})
option(CALC_BUILD_DOCS      "Add the 'docs' target (requires Doxygen)"   ${PROJECT_IS_TOP_LEVEL})
option(CALC_INSTALL         "Generate the install target"                ${PROJECT_IS_TOP_LEVEL})
option(CALC_WARNINGS_AS_ERRORS "Treat compiler warnings as errors"       OFF)
option(CALC_SANITIZERS      "Build tests and examples with ASan+UBSan"   OFF)

# ---------------------------------------------------------------------------
# The library: a single header, exported as calc::calc
# ---------------------------------------------------------------------------
add_library(calc INTERFACE)
add_library(calc::calc ALIAS calc)

target_include_directories(calc INTERFACE
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(calc INTERFACE cxx_std_20)

# Warning/sanitizer flags for the targets built in this project only
add_library(calc_dev_flags INTERFACE)
if(MSVC)
  target_compile_options(calc_dev_flags INTERFACE /W4 /permissive- /utf-8
    $<$<BOOL:${CALC_WARNINGS_AS_ERRORS}>:/WX>)
else()
  target_compile_options(calc_dev_flags INTERFACE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
    -Wnon-virtual-dtor -Wold-style-cast -Wcast-align -Woverloaded-virtual
    -Wnull-dereference -Wdouble-promotion -Wimplicit-fallthrough
    $<$<BOOL:${CALC_WARNINGS_AS_ERRORS}>:-Werror>)
  if(CALC_SANITIZERS)
    target_compile_options(calc_dev_flags INTERFACE
      -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    target_link_options(calc_dev_flags INTERFACE -fsanitize=address,undefined)
  endif()
endif()

if(CALC_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()

if(CALC_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(CALC_BUILD_DOCS)
  add_subdirectory(docs_src)
endif()

# ---------------------------------------------------------------------------
# Installation and package config: find_package(calc 6 REQUIRED CONFIG)
# ---------------------------------------------------------------------------
if(CALC_INSTALL)
  set(CALC_CMAKE_DIR ${CMAKE_INSTALL_DATADIR}/cmake/calc)

  install(TARGETS calc EXPORT calcTargets)
  install(FILES include/calc.hh DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
  install(FILES license.txt README.md DESTINATION ${CMAKE_INSTALL_DOCDIR})
  install(EXPORT calcTargets NAMESPACE calc:: DESTINATION ${CALC_CMAKE_DIR})

  configure_package_config_file(cmake/calcConfig.cmake.in
    ${PROJECT_BINARY_DIR}/calcConfig.cmake
    INSTALL_DESTINATION ${CALC_CMAKE_DIR})
  write_basic_package_version_file(${PROJECT_BINARY_DIR}/calcConfigVersion.cmake
    COMPATIBILITY SameMajorVersion
    ARCH_INDEPENDENT)
  install(FILES
    ${PROJECT_BINARY_DIR}/calcConfig.cmake
    ${PROJECT_BINARY_DIR}/calcConfigVersion.cmake
    DESTINATION ${CALC_CMAKE_DIR})
endif()
