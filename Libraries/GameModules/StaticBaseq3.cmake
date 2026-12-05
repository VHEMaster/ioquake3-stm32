# Reuse the same source inventories as the loadable baseq3 modules.
set(game_module_dir "${CMAKE_CURRENT_LIST_DIR}")
set(static_game_modules "")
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
    set_property(TARGET ${module_target} PROPERTY C_STANDARD 11)
    if(MSVC)
        target_compile_options(${module_target} PRIVATE
            "/FI${game_module_dir}/static_module_symbols.h" /Zc:preprocessor)
    else()
        target_compile_options(${module_target} PRIVATE
            -include "${game_module_dir}/static_module_symbols.h")
    endif()
    list(APPEND static_game_modules ${module_target})
endforeach()

foreach(engine IN ITEMS "${CLIENT_BINARY}" "${SERVER_BINARY}")
    if(TARGET "${engine}")
        target_link_libraries(${engine} PRIVATE ${static_game_modules})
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
    target_link_libraries(static-baseq3-smoke PRIVATE ${static_game_modules} ${COMMON_LIBRARIES})
    add_test(NAME static-baseq3-smoke COMMAND static-baseq3-smoke)
endif()
