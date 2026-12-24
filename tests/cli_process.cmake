execute_process(COMMAND "${APP}" --empty --batch
    INPUT_FILE "${ROOT}/examples/session.txt"
    OUTPUT_VARIABLE output ERROR_VARIABLE error RESULT_VARIABLE result)
if(NOT result EQUAL 0 OR NOT error STREQUAL "" OR NOT output MATCHES "completed: 1" OR NOT output MATCHES "139.83 RUB")
    message(FATAL_ERROR "User session failed: ${result}\n${output}\n${error}")
endif()

execute_process(COMMAND "${APP}" --unsupported OUTPUT_VARIABLE output ERROR_VARIABLE error RESULT_VARIABLE result)
if(NOT result EQUAL 2 OR NOT error MATCHES "Usage:")
    message(FATAL_ERROR "Unknown CLI flag must return 2: ${result}, ${error}")
endif()

execute_process(COMMAND "${APP}" --demo --empty OUTPUT_VARIABLE output ERROR_VARIABLE error RESULT_VARIABLE result)
if(NOT result EQUAL 2)
    message(FATAL_ERROR "Incompatible modes must return 2")
endif()

execute_process(COMMAND "${APP}" --empty --batch
    INPUT_FILE "${ROOT}/tests/invalid_session.txt"
    OUTPUT_VARIABLE output ERROR_VARIABLE error RESULT_VARIABLE result)
if(NOT result EQUAL 1 OR NOT error MATCHES "Vehicle not found" OR NOT output MATCHES "completed: 0")
    message(FATAL_ERROR "Failed command must return 1, continue processing and preserve state")
endif()
