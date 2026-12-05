set(CUBE "${THIRD_PARTY}/STM32CubeH7")
set(CMSIS "${CUBE}/Drivers/CMSIS")
set(ST_TEMPLATE "${CUBE}/Projects/STM32H747I-DISCO/Templates_LL")
set(BOARD_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(IOQ3_CORE "both" CACHE STRING "CM7, CM4 or both")
set_property(CACHE IOQ3_CORE PROPERTY STRINGS CM7 CM4 both)

option(IOQ3_BOARD_SMOKE "Build the board diagnostics instead of the firmware application" OFF)
if(IOQ3_STM32_SWGL_DEMO AND (IOQ3_BOARD_SMOKE OR IOQ3_CORE STREQUAL "CM4"))
    message(FATAL_ERROR "The swGL demo requires CM7 application firmware")
endif()

if(IOQ3_STM32_GAME AND (IOQ3_BOARD_SMOKE OR IOQ3_STM32_SWGL_DEMO OR IOQ3_CORE STREQUAL "CM4"))
    message(FATAL_ERROR "The STM32 game requires CM7 application firmware")
endif()
if(IOQ3_STM32_GAME)
    include("${BOARD_DIR}/Game.cmake")
endif()

function(add_core core cpu fpu)
    set(target ioq3-${core})
    set(core_template "${ST_TEMPLATE}/STM32CubeIDE/${core}")
    set(linker "${core_template}/STM32H747XIHX_FLASH.ld")
    set(startup "${core_template}/Example/User/Startup/startup_stm32h747xihx.s")
    add_executable(${target}
        "${startup}"
        "${ST_TEMPLATE}/Common/Src/system_stm32h7xx.c"
        "${BOARD_DIR}/${core}/main.c")
    if(IOQ3_BOARD_SMOKE)
        target_sources(${target} PRIVATE "${BOARD_DIR}/Common/board_smoke.c")
        target_compile_definitions(${target} PRIVATE IOQ3_BOARD_SMOKE)
    endif()
    target_include_directories(${target} PRIVATE
        "${CMSIS}/Include"
        "${CMSIS}/Device/ST/STM32H7xx/Include"
        "${BOARD_DIR}/Common")
    target_compile_definitions(${target} PRIVATE
        STM32H747xx CORE_${core} USE_PWR_DIRECT_SMPS_SUPPLY)
    if(core STREQUAL "CM7")
        set(hal "${CUBE}/Drivers/STM32H7xx_HAL_Driver")
        set(bsp "${CUBE}/Drivers/BSP/STM32H747I-DISCO")
        target_sources(${target} PRIVATE
            "${BOARD_DIR}/CM7/board_startup.c"
            "${BOARD_DIR}/CM7/stm32h7xx_it.c"
            "${BOARD_DIR}/CM7/board_memory.c"
            "${BOARD_DIR}/CM7/board_storage.c"
            "${hal}/Src/stm32h7xx_hal.c"
            "${hal}/Src/stm32h7xx_hal_cortex.c"
            "${hal}/Src/stm32h7xx_hal_exti.c"
            "${hal}/Src/stm32h7xx_hal_flash.c"
            "${hal}/Src/stm32h7xx_hal_flash_ex.c"
            "${hal}/Src/stm32h7xx_hal_gpio.c"
            "${hal}/Src/stm32h7xx_hal_mdma.c"
            "${hal}/Src/stm32h7xx_hal_pwr.c"
            "${hal}/Src/stm32h7xx_hal_pwr_ex.c"
            "${hal}/Src/stm32h7xx_hal_rcc.c"
            "${hal}/Src/stm32h7xx_hal_rcc_ex.c"
            "${hal}/Src/stm32h7xx_hal_qspi.c"
            "${hal}/Src/stm32h7xx_hal_sdram.c"
            "${hal}/Src/stm32h7xx_hal_sd.c"
            "${hal}/Src/stm32h7xx_hal_sd_ex.c"
            "${hal}/Src/stm32h7xx_ll_sdmmc.c"
            "${hal}/Src/stm32h7xx_ll_fmc.c"
            "${bsp}/stm32h747i_discovery.c"
            "${bsp}/stm32h747i_discovery_qspi.c"
            "${bsp}/stm32h747i_discovery_sdram.c"
            "${bsp}/stm32h747i_discovery_sd.c"
            "${bsp}/../Components/is42s32800j/is42s32800j.c"
            "${bsp}/../Components/mt25tl01g/mt25tl01g.c")
        set_property(SOURCE
            "${bsp}/stm32h747i_discovery.c"
            "${bsp}/stm32h747i_discovery_qspi.c"
            "${bsp}/../Components/mt25tl01g/mt25tl01g.c"
            APPEND PROPERTY COMPILE_OPTIONS -Wno-unused-parameter)
        target_include_directories(${target} PRIVATE
            "${hal}/Inc"
            "${bsp}"
            "${BOARD_DIR}/CM7")
        target_compile_definitions(${target} PRIVATE USE_HAL_DRIVER USE_STM32H747I_DISCO)
        if(IOQ3_BOARD_SMOKE)
            target_link_libraries(${target} PRIVATE ioq3-map-probe)
        else()
            set(lcd "${bsp}/stm32h747i_discovery_lcd.c")
            # SDRAM is initialized by the board startup before the LCD is started.
            set_property(SOURCE "${lcd}" APPEND PROPERTY COMPILE_DEFINITIONS DATA_IN_ExtSDRAM)
            target_sources(${target} PRIVATE
                "${BOARD_DIR}/CM7/board_display.c"
                "${BOARD_DIR}/CM7/board_console.c"
                "${CUBE}/Utilities/Fonts/font16.c"
                "${lcd}"
                "${bsp}/stm32h747i_discovery_bus.c"
                "${bsp}/../Components/nt35510/nt35510.c"
                "${bsp}/../Components/nt35510/nt35510_reg.c"
                "${bsp}/../Components/otm8009a/otm8009a.c"
                "${bsp}/../Components/otm8009a/otm8009a_reg.c"
                "${hal}/Src/stm32h7xx_hal_dma.c"
                "${hal}/Src/stm32h7xx_hal_dma2d.c"
                "${hal}/Src/stm32h7xx_hal_i2c.c"
                "${hal}/Src/stm32h7xx_hal_i2c_ex.c"
                "${hal}/Src/stm32h7xx_hal_dsi.c"
                "${hal}/Src/stm32h7xx_hal_ltdc.c"
                "${hal}/Src/stm32h7xx_hal_ltdc_ex.c"
                "${PROJECT_SOURCE_DIR}/Platform/FatFs/loose_files.c")
            target_include_directories(${target} PRIVATE
                "${bsp}/../Components/Common"
                "${CUBE}/Utilities/Fonts"
                "${PROJECT_SOURCE_DIR}/Platform/FatFs")
            target_link_libraries(${target} PRIVATE fatfs-static)
            if(IOQ3_STM32_GAME OR IOQ3_STM32_SWGL_DEMO)
                set(presenter "${BOARD_DIR}/CM7/swgl_display.c")
                target_sources(${target} PRIVATE "${presenter}")
                set_property(SOURCE "${presenter}" APPEND PROPERTY COMPILE_OPTIONS -O2)
            endif()
            if(IOQ3_STM32_GAME)
                add_board_game(${target} "${linker}")
                set(linker "${CMAKE_CURRENT_BINARY_DIR}/ioq3-game.ld")
            elseif(IOQ3_STM32_SWGL_DEMO)
                set(demo "${BOARD_DIR}/CM7/swgl_demo.cpp")
                target_sources(${target} PRIVATE "${demo}")
                set_property(SOURCE "${demo}" APPEND PROPERTY COMPILE_OPTIONS -O2)
                target_compile_definitions(${target} PRIVATE IOQ3_STM32_SWGL_DEMO)
                target_link_libraries(${target} PRIVATE swgl-portable)
            endif()
        endif()
    endif()
    set(arch -mcpu=${cpu} -mthumb -mfpu=${fpu} -mfloat-abi=hard)
    target_compile_options(${target} PRIVATE ${arch}
        -ffunction-sections -fdata-sections
        "$<$<COMPILE_LANGUAGE:C>:-Wall;-Wextra>")
    target_link_options(${target} PRIVATE ${arch}
        --specs=nano.specs --specs=nosys.specs
        "-T${linker}" "-Wl,-Map,${CMAKE_BINARY_DIR}/${target}.map"
        -Wl,--gc-sections -Wl,--print-memory-usage)
    set(listing_script "${PROJECT_SOURCE_DIR}/cmake/GenerateListing.cmake")
    set(listing "${CMAKE_BINARY_DIR}/${target}.list")
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${linker}" "${listing_script}")
    set_target_properties(${target} PROPERTIES
        SUFFIX ".elf" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    # A flat binary would fill the reserved gap in bank 2.
    if(IOQ3_STM32_GAME_XIP AND core STREQUAL "CM7")
        set(image "${CMAKE_BINARY_DIR}/${target}")
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${CMAKE_OBJCOPY}" -O ihex "$<TARGET_FILE:${target}>" "${image}.hex"
            COMMAND "${CMAKE_OBJCOPY}" -O ihex --remove-section=.ioq3_code
                "$<TARGET_FILE:${target}>" "${image}-internal.hex"
            COMMAND "${CMAKE_OBJCOPY}" -O binary --only-section=.ioq3_code
                "$<TARGET_FILE:${target}>" "${image}-qspi.bin"
            BYPRODUCTS "${image}.hex" "${image}-internal.hex" "${image}-qspi.bin"
            VERBATIM)
    elseif(NOT (IOQ3_STM32_GAME AND core STREQUAL "CM7"))
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${CMAKE_OBJCOPY}" -O binary "$<TARGET_FILE:${target}>" "${CMAKE_BINARY_DIR}/${target}.bin"
            VERBATIM)
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${CMAKE_SIZE}" "$<TARGET_FILE:${target}>"
        COMMAND "${CMAKE_COMMAND}" "-DOBJDUMP=${CMAKE_OBJDUMP}"
            "-DELF=$<TARGET_FILE:${target}>" "-DLISTING=${listing}" -P "${listing_script}"
        BYPRODUCTS "${listing}"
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

