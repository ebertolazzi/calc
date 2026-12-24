foreach(example IN ITEMS calculator basic_usage)
  add_executable(calc_${example} ${example}.cc)
  target_link_libraries(calc_${example} PRIVATE calc::calc calc_dev_flags)
  set_target_properties(calc_${example} PROPERTIES OUTPUT_NAME ${example})
endforeach()

# basic_usage reads the sample input file
add_custom_command(TARGET calc_basic_usage POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          ${PROJECT_SOURCE_DIR}/tests/data/road.calc $<TARGET_FILE_DIR:calc_basic_usage>/road.calc)
