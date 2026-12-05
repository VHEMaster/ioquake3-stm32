# Keep the upstream project isolated: its build uses CMAKE_SOURCE_DIR.
include(ExternalProject)
option(IOQ3_DESKTOP_STATIC_BASEQ3 "Build the desktop engine with static baseq3 modules" OFF)
option(IOQ3_DESKTOP_DYNAMIC_RENDERER "Load desktop GL1 as a renderer module" OFF)
option(IOQ3_RENDERER_SWGL "Use the software GL1 backend on desktop" OFF)
if(IOQ3_DESKTOP_STATIC_BASEQ3)
    set(build_game_libraries OFF)
else()
    set(build_game_libraries ON)
endif()
set(IOQ3_DESKTOP_BINARY_DIR "${CMAKE_BINARY_DIR}/desktop")
ExternalProject_Add(ioq3-desktop
    SOURCE_DIR "${THIRD_PARTY}/ioquake3"
    BINARY_DIR "${IOQ3_DESKTOP_BINARY_DIR}"
    CMAKE_GENERATOR "${CMAKE_GENERATOR}"
    CMAKE_ARGS
        "-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}"
        "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}"
        "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
        -DBUILD_CLIENT=ON
        -DBUILD_SERVER=ON
        -DBUILD_RENDERER_GL1=ON
        -DBUILD_RENDERER_GL2=OFF
        -DBUILD_GAME_LIBRARIES=${build_game_libraries}
        -DIOQ3_STATIC_BASEQ3=${IOQ3_DESKTOP_STATIC_BASEQ3}
        -DBUILD_TESTING=${BUILD_TESTING}
        -DBUILD_GAME_QVMS=OFF
        -DIOQ3_LOOSE_FILES=ON
        "-DUSE_RENDERER_DLOPEN=${IOQ3_DESKTOP_DYNAMIC_RENDERER}"
        "-DIOQ3_RENDERER_SWGL=${IOQ3_RENDERER_SWGL}"
        "-DSWGL_SIMD=${SWGL_SIMD}"
        -DUSE_HTTP=OFF
        -DUSE_OPENAL=OFF
        -DUSE_CODEC_VORBIS=OFF
        -DUSE_CODEC_OPUS=OFF
        -DUSE_VOIP=OFF
        -DUSE_MUMBLE=OFF
    INSTALL_COMMAND ""
    BUILD_ALWAYS TRUE
)

if(IOQ3_DESKTOP_STATIC_BASEQ3 AND BUILD_TESTING)
    add_test(NAME static-baseq3-smoke
        COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${IOQ3_DESKTOP_BINARY_DIR}"
            --output-on-failure --no-tests=error -R "^static-baseq3-smoke$")
endif()

