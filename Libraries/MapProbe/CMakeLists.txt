set(IOQ3_CODE "${THIRD_PARTY}/ioquake3/code")
add_library(ioq3-map-probe STATIC EXCLUDE_FROM_ALL
    map_probe.c
    "${PROJECT_SOURCE_DIR}/Platform/FatFs/loose_files.c"
    "${IOQ3_CODE}/qcommon/cm_load.c"
    "${IOQ3_CODE}/qcommon/cm_patch.c"
    "${IOQ3_CODE}/qcommon/cm_polylib.c"
    "${IOQ3_CODE}/qcommon/cm_test.c"
    "${IOQ3_CODE}/qcommon/md4.c"
    "${IOQ3_CODE}/qcommon/q_math.c"
    "${IOQ3_CODE}/qcommon/q_shared.c")
target_include_directories(ioq3-map-probe
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/Platform/FatFs"
    PRIVATE "${IOQ3_CODE}")
target_compile_definitions(ioq3-map-probe PRIVATE IOQ3_PLATFORM_STM32 IOQ3_MAP_PROBE)
target_link_libraries(ioq3-map-probe PUBLIC fatfs-static PRIVATE stm32-cm7-options m)
