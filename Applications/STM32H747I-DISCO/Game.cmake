set(SOURCE_DIR "${THIRD_PARTY}/ioquake3/code")
set(CMAKE_MODULE_PATH "${THIRD_PARTY}/ioquake3/cmake" ${CMAKE_MODULE_PATH})
set(IOQ3_STATIC_BASEQ3 ON)
set(BUILD_TESTING OFF)
set(BUILD_CLIENT ON)
set(BUILD_RENDERER_GL1 ON)
set(USE_INTERNAL_JPEG ON)
set(JPEG_VERSION 9f)
set(USE_INTERNAL_ZLIB ON)
set(ZLIB_VERSION 1.3.1)

include(shared_sources)
include(client_sources)
include(libraries/jpeg)
include(libraries/zlib)
include(renderer_gl1)
include(basegame)
include("${PROJECT_SOURCE_DIR}/Libraries/GameModules/StaticBaseq3.cmake")

list(REMOVE_ITEM COMMON_SOURCES
    "${SOURCE_DIR}/qcommon/net_ip.c"
    "${static_vm_dir}/static_vm.c")
list(REMOVE_ITEM CLIENT_SOURCES
    "${SOURCE_DIR}/sdl/sdl_input.c"
    "${SOURCE_DIR}/sdl/sdl_snd.c"
    "${SOURCE_DIR}/client/libmumblelink.c")

add_library(ioq3-engine STATIC
    ${COMMON_SOURCES} ${CLIENT_SOURCES} ${SERVER_SOURCES} ${BOTLIB_SOURCES}
    ${RENDERER_COMMON_SOURCES} ${RENDERER_GL1_SOURCES}
    ${CLIENT_LIBRARY_SOURCES} ${RENDERER_LIBRARY_SOURCES}
    "${game_module_dir}/static_vm.c"
    "${BOARD_DIR}/CM7/game_input.c"
    "${BOARD_DIR}/CM7/game_net.c"
    "${BOARD_DIR}/CM7/game_glimp.c")
set(IOQ3_STM32_AUDIO_BUFFER_MS "" CACHE STRING "Override the CM7 headphone PCM buffer duration in milliseconds")
target_include_directories(ioq3-engine PRIVATE "${SOURCE_DIR}" "${BOARD_DIR}/CM7"
    "${SOURCE_DIR}/thirdparty/SDL2-2.32.8/include"
    ${CLIENT_INCLUDE_DIRS} ${RENDERER_INCLUDE_DIRS})
target_compile_definitions(ioq3-engine PRIVATE
    BOTLIB IOQ3_PLATFORM_STM32 IOQ3_STATIC_BASEQ3 IOQ3_LOOSE_FILES
    USE_INTERNAL_SDL_HEADERS USE_INTERNAL_JPEG USE_INTERNAL_ZLIB ${CLIENT_DEFINITIONS})
if(NOT IOQ3_STM32_AUDIO_BUFFER_MS STREQUAL "")
    target_compile_definitions(ioq3-engine PRIVATE IOQ3_STM32_AUDIO_BUFFER_MS=${IOQ3_STM32_AUDIO_BUFFER_MS})
endif()
target_link_libraries(ioq3-engine PRIVATE stm32-cm7-options swgl-portable lwip-static)
target_compile_options(ioq3-engine PRIVATE -O3)
target_compile_options(swgl-portable PRIVATE -O3)

foreach(module IN LISTS static_game_modules)
    target_link_libraries(${module} PRIVATE stm32-cm7-options)
    target_compile_options(${module} PRIVATE -Os -g3)
endforeach()

if(IOQ3_STM32_GAME_XIP)
    # QSPI is outside the range of the internal ARM unwind table.
    foreach(library IN ITEMS ioq3-engine ${static_game_modules})
        target_compile_options(${library} PRIVATE -fno-unwind-tables -fno-asynchronous-unwind-tables)
    endforeach()
endif()

function(add_board_game target board_linker)
    # Keep ST's startup and interrupt table. The game needs a larger stack.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${board_linker}")
    file(READ "${board_linker}" script)
    string(REPLACE "\r\n" "\n" script "${script}")
    string(REGEX REPLACE "_estack[ \t]*=[^\n]*"
        "_sstack = ORIGIN(STACK_RAM);\n_estack = ORIGIN(STACK_RAM) + LENGTH(STACK_RAM);"
        script "${script}")
    string(REPLACE "MEMORY\n{" "MEMORY\n{\nSTACK_RAM (rw) : ORIGIN = 0x24000000, LENGTH = 512K" script "${script}")
    string(REPLACE "MEMORY\n{" "MEMORY\n{\nVM_RAM (rw) : ORIGIN = 0xD0100000, LENGTH = 31232K" script "${script}")
    string(REPLACE "MEMORY\n{" "MEMORY\n{\nTOUCH_RAM (rw) : ORIGIN = 0xD1F80000, LENGTH = 512K" script "${script}")
    string(REPLACE "MEMORY\n{" "MEMORY\n{\nETH_DMA_RAM (rw) : ORIGIN = 0x30000000, LENGTH = 32K" script "${script}")
    if(IOQ3_STM32_GAME_XIP)
        set(game_flash "GAME_FLASH (rx) : ORIGIN = 0x90000000, LENGTH = 8M")
        set(code_layout "${BOARD_DIR}/GameXipCode.ld")
        target_compile_definitions(${target} PRIVATE IOQ3_STM32_GAME_XIP)
    else()
        set(game_flash "GAME_FLASH (rx) : ORIGIN = 0x08120000, LENGTH = 896K")
        set(code_layout "${BOARD_DIR}/GameCode.ld")
    endif()
    string(REPLACE "MEMORY\n{" "MEMORY\n{\n${game_flash}" script "${script}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${code_layout}" "${BOARD_DIR}/GameMemory.ld")
    file(READ "${code_layout}" code)
    string(REPLACE "  .text :" "${code}\n  .text :" script "${script}")
    file(READ "${BOARD_DIR}/GameMemory.ld" sections)
    string(REPLACE "  .data :" "${sections}\n  .data :" script "${script}")
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/ioq3-game.ld" CONTENT "${script}" @ONLY)

    target_sources(${target} PRIVATE
        "${BOARD_DIR}/CM7/board_audio.c"
        "${BOARD_DIR}/CM7/board_network.c"
        "${hal}/Src/stm32h7xx_hal_eth.c"
        "${bsp}/../Components/lan8742/lan8742.c"
        "${BOARD_DIR}/CM7/board_buttons.c"
        "${BOARD_DIR}/CM7/board_touch.c"
        "${BOARD_DIR}/CM7/board_touch_controls.c"
        "${BOARD_DIR}/CM7/board_touch_overlay.c"
        "${hal}/Src/stm32h7xx_hal_sai.c"
        "${hal}/Src/stm32h7xx_hal_sai_ex.c"
        "${bsp}/../Components/wm8994/wm8994.c"
        "${bsp}/../Components/wm8994/wm8994_reg.c"
        "${BOARD_DIR}/CM7/game_system.c"
        "${BOARD_DIR}/CM7/game_files.c")
    target_include_directories(${target} PRIVATE
        "${bsp}/../Components/wm8994"
        "${bsp}/../Components/lan8742"
        "${bsp}/../Components/ft6x06")
    target_compile_definitions(${target} PRIVATE IOQ3_STM32_GAME)
    if(NOT IOQ3_STM32_AUDIO_BUFFER_MS STREQUAL "")
        target_compile_definitions(${target} PRIVATE IOQ3_STM32_AUDIO_BUFFER_MS=${IOQ3_STM32_AUDIO_BUFFER_MS})
    endif()
    # Console formatting, cvars and map data use floating-point stdio.
    target_link_options(${target} PRIVATE "LINKER:-u,_printf_float" "LINKER:-u,_scanf_float")
    target_link_libraries(${target} PRIVATE ioq3-engine swgl-portable lwip-static m)
    link_static_baseq3(${target})
endfunction()
