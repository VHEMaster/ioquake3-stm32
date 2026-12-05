# Reuse the same source inventories as the loadable baseq3 modules.
set(game_module_dir "${CMAKE_CURRENT_LIST_DIR}")
set(static_game_modules "")
if(NOT MSVC)
    include("${game_module_dir}/StaticVmLinker.cmake")
    set(static_vm_linker "${CMAKE_CURRENT_BINARY_DIR}/static-baseq3-vm")
    if(CMAKE_SYSTEM_NAME STREQUAL "Generic")
        ioq3_static_vm_linker_script("${static_vm_linker}" VM_RAM FLASH)
    else()
        ioq3_static_vm_linker_script("${static_vm_linker}")
    endif()
endif()
foreach(module IN ITEMS GAME CGAME UI)
    string(TOLOWER "${module}" module_name)
    set(module_target "baseq3-${module_name}")
    if(module STREQUAL "GAME")
        set(module_definition QAGAME)
    else()
        set(module_definition "${module}")
    endif()

    add_library(${module_target} STATIC ${${module}_SOURCES_BASEGAME} ${${module}_BINARY_SOURCES})
    target_compile_definitions(${module_target} PRIVATE
        ${module_definition} IOQ3_STATIC_GAME_MODULE IOQ3_MODULE_PREFIX=ioq3_${module_name}_)
    target_include_directories(${module_target} PRIVATE "${game_module_dir}")
    set_target_properties(${module_target} PROPERTIES
        C_STANDARD 11 INTERPROCEDURAL_OPTIMIZATION FALSE)
    if(CMAKE_SYSTEM_NAME STREQUAL "Generic")
        target_compile_definitions(${module_target} PRIVATE IOQ3_PLATFORM_STM32)
    endif()
    if(MSVC)
        target_compile_options(${module_target} PRIVATE
            "/FI${game_module_dir}/static_module_symbols.h"
            "/FI${game_module_dir}/static_vm_sections.h" /Zc:preprocessor /Gw-)
    else()
        target_compile_options(${module_target} PRIVATE
            -include "${game_module_dir}/static_module_symbols.h")
    endif()
    list(APPEND static_game_modules ${module_target})
endforeach()

function(link_static_baseq3 engine)
    target_sources(${engine} PRIVATE "${game_module_dir}/static_vm_state.c")
    if(CMAKE_SYSTEM_NAME STREQUAL "Generic")
        target_compile_definitions(${engine} PRIVATE IOQ3_PLATFORM_STM32)
    endif()
    target_link_libraries(${engine} PRIVATE ${static_game_modules})
    if(NOT MSVC)
        if(NOT CMAKE_SYSTEM_NAME STREQUAL "Generic")
            target_link_options(${engine} PRIVATE
                "LINKER:-T,${static_vm_linker}-data.ld" "LINKER:-T,${static_vm_linker}-bss.ld")
        else()
            target_link_options(${engine} PRIVATE "LINKER:-L,${CMAKE_CURRENT_BINARY_DIR}")
        endif()
        set_property(TARGET ${engine} APPEND PROPERTY LINK_DEPENDS
            "${static_vm_linker}-data.ld" "${static_vm_linker}-bss.ld")
    endif()
endfunction()

foreach(engine IN ITEMS "${CLIENT_BINARY}" "${SERVER_BINARY}")
    if(TARGET "${engine}")
        link_static_baseq3(${engine})
    endif()
endforeach()

include(CTest)
if(BUILD_TESTING)
    add_executable(static-baseq3-smoke
        "${game_module_dir}/../../Tests/static_baseq3_smoke.c"
        "${game_module_dir}/static_vm.c"
        "${SOURCE_DIR}/qcommon/q_shared.c"
        "${SOURCE_DIR}/qcommon/q_math.c")
    target_include_directories(static-baseq3-smoke PRIVATE "${SOURCE_DIR}")
    link_static_baseq3(static-baseq3-smoke)
    target_link_libraries(static-baseq3-smoke PRIVATE ${COMMON_LIBRARIES})
    add_test(NAME static-baseq3-smoke COMMAND static-baseq3-smoke)
endif()
