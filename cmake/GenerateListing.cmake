execute_process(
    COMMAND "${OBJDUMP}" -d -S -l -C "${ELF}"
    OUTPUT_FILE "${LISTING}.tmp"
    RESULT_VARIABLE result)
if(NOT result STREQUAL "0")
    file(REMOVE "${LISTING}.tmp")
    message(FATAL_ERROR "objdump failed for ${ELF}: ${result}")
endif()
file(RENAME "${LISTING}.tmp" "${LISTING}")
