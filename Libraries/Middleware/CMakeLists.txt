add_library(stm32-cm7-options INTERFACE)
set(CUBE "${THIRD_PARTY}/STM32CubeH7")
set(CMSIS "${CUBE}/Drivers/CMSIS")
target_compile_definitions(stm32-cm7-options INTERFACE STM32H747xx CORE_CM7)
target_compile_options(stm32-cm7-options INTERFACE
    -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard
    -ffunction-sections -fdata-sections)
target_include_directories(stm32-cm7-options INTERFACE
    "${CMSIS}/Include" "${CMSIS}/Device/ST/STM32H7xx/Include")
add_subdirectory("${PROJECT_SOURCE_DIR}/Libraries/fatfs-static" fatfs)
add_subdirectory("${PROJECT_SOURCE_DIR}/Libraries/freertos-static" freertos)
add_subdirectory("${PROJECT_SOURCE_DIR}/Libraries/lwip-static" lwip)
add_custom_target(stm32-middleware DEPENDS fatfs-static freertos-static lwip-static)
