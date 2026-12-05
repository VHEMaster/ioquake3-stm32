set(RTOS_SOURCE "${THIRD_PARTY}/FreeRTOS/Source")
set(RTOS_PORT "${RTOS_SOURCE}/portable/GCC/ARM_CM7/r0p1")
add_library(freertos-static STATIC EXCLUDE_FROM_ALL
    "${RTOS_SOURCE}/tasks.c"
    "${RTOS_SOURCE}/queue.c"
    "${RTOS_SOURCE}/list.c"
    "${RTOS_SOURCE}/event_groups.c"
    "${RTOS_SOURCE}/stream_buffer.c"
    "${RTOS_SOURCE}/timers.c"
    "${RTOS_PORT}/port.c"
    "${RTOS_SOURCE}/portable/MemMang/heap_4.c")
target_include_directories(freertos-static PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Config" "${RTOS_SOURCE}/include" "${RTOS_PORT}")
target_link_libraries(freertos-static PUBLIC stm32-cm7-options)
