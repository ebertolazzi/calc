# Run ${EXE} with ${INPUT} as standard input (used to test the REPL).
execute_process(COMMAND ${EXE} INPUT_FILE ${INPUT} RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "${EXE} exited with ${rc}")
endif()
