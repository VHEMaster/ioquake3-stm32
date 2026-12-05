set(FATFS_SOURCE "${THIRD_PARTY}/FatFs/source")
add_library(fatfs-static STATIC EXCLUDE_FROM_ALL
    "${FATFS_SOURCE}/ff.c"
    "${FATFS_SOURCE}/ffunicode.c"
    "${FATFS_SOURCE}/diskio.c"
    "${FATFS_SOURCE}/ff_gen_drv.c")
target_include_directories(fatfs-static PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Config" "${FATFS_SOURCE}")
target_link_libraries(fatfs-static PRIVATE stm32-cm7-options)
