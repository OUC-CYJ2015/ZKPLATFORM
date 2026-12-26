cmake_minimum_required(VERSION 3.16)
execute_process(COMMAND "${PROBE}" "${MODE}" TIMEOUT 25
    OUTPUT_FILE "${LOG}" ERROR_FILE "${LOG}" RESULT_VARIABLE code)
file(WRITE "${LOG}.exit" "${code}")
