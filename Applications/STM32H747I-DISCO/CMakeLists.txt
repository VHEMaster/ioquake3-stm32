set(CUBE "${THIRD_PARTY}/STM32CubeH7")
set(CMSIS "${CUBE}/Drivers/CMSIS")
set(ST_TEMPLATE "${CUBE}/Projects/STM32H747I-DISCO/Templates_LL")
set(BOARD_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(IOQ3_CORE "both" CACHE STRING "CM7, CM4 or both")
set_property(CACHE IOQ3_CORE PROPERTY STRINGS CM7 CM4 both)

function(add_core core cpu fpu)
    set(target ioq3-${core})
    set(core_template "${ST_TEMPLATE}/STM32CubeIDE/${core}")
    set(linker "${core_template}/STM32H747XIHX_FLASH.ld")
    set(startup "${core_template}/Example/User/Startup/startup_stm32h747xihx.s")
    add_executable(${target}
        "${startup}"
        "${ST_TEMPLATE}/Common/Src/system_stm32h7xx.c"
        "${BOARD_DIR}/${core}/main.c"
        "${BOARD_DIR}/Common/board_smoke.c")
    target_include_directories(${target} PRIVATE
        "${CMSIS}/Include"
        "${CMSIS}/Device/ST/STM32H7xx/Include"
        "${BOARD_DIR}/Common")
    target_compile_definitions(${target} PRIVATE
        STM32H747xx CORE_${core} USE_PWR_DIRECT_SMPS_SUPPLY)
    set(arch -mcpu=${cpu} -mthumb -mfpu=${fpu} -mfloat-abi=hard)
    target_compile_options(${target} PRIVATE ${arch}
        -ffunction-sections -fdata-sections
        "$<$<COMPILE_LANGUAGE:C>:-Wall;-Wextra>")
    target_link_options(${target} PRIVATE ${arch}
        --specs=nano.specs --specs=nosys.specs
        "-T${linker}" "-Wl,-Map,${CMAKE_BINARY_DIR}/${target}.map"
        -Wl,--gc-sections -Wl,--print-memory-usage)
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${linker}")
    set_target_properties(${target} PROPERTIES
        SUFFIX ".elf" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${CMAKE_OBJCOPY}" -O binary "$<TARGET_FILE:${target}>" "${CMAKE_BINARY_DIR}/${target}.bin"
        COMMAND "${CMAKE_SIZE}" "$<TARGET_FILE:${target}>"
        VERBATIM)
endfunction()

if(IOQ3_CORE STREQUAL "CM7" OR IOQ3_CORE STREQUAL "both")
    add_core(CM7 cortex-m7 fpv5-d16)
endif()
if(IOQ3_CORE STREQUAL "CM4" OR IOQ3_CORE STREQUAL "both")
    add_core(CM4 cortex-m4 fpv4-sp-d16)
endif()
if(NOT TARGET ioq3-CM7 AND NOT TARGET ioq3-CM4)
    message(FATAL_ERROR "Unknown IOQ3_CORE: ${IOQ3_CORE}")
endif()
