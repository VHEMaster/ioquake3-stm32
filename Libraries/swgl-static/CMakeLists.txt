set(SWGL_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../../ThirdParty/swGL/swGL")
set(SWGL_SIMD "auto" CACHE STRING "swGL SIMD backend: auto, scalar or sse41")
set_property(CACHE SWGL_SIMD PROPERTY STRINGS auto scalar sse41)

string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" swgl_arch)
set(swgl_simd "${SWGL_SIMD}")
if(swgl_simd STREQUAL "auto")
    if(swgl_arch MATCHES "^(x86|amd64|i[3-6]86)")
        set(swgl_simd sse41)
    else()
        set(swgl_simd scalar)
    endif()
endif()
if(NOT swgl_simd MATCHES "^(scalar|sse41)$")
    message(FATAL_ERROR "Unknown swGL SIMD backend: ${swgl_simd}")
endif()
if(swgl_simd STREQUAL "sse41" AND NOT swgl_arch MATCHES "^(x86|amd64|i[3-6]86)")
    message(FATAL_ERROR "The swGL SSE4.1 backend requires x86")
endif()

set(swgl_core
    Clipper.cpp CommandClearColor.cpp CommandClearDepth.cpp CommandDrawTriangle.cpp
    Context.cpp DrawSurface.cpp Matrix.cpp MatrixStack.cpp OpenGL.cpp Renderer.cpp
    TexCoordGen.cpp TextureManager.cpp TextureSampler.cpp Vector.cpp VertexPipeline.cpp)
list(TRANSFORM swgl_core PREPEND "${SWGL_SOURCE}/")

# Reuse the reference export list to keep the GL proc table in sync.
file(STRINGS "${SWGL_SOURCE}/swGL.def" gl_exports REGEX "^[ \t]+gl[A-Za-z0-9]+[ \t]*=")
set(entries "")
foreach(export IN LISTS gl_exports)
    string(REGEX REPLACE "^[ \t]+(gl[A-Za-z0-9]+)[ \t]*=[ \t]*(glDrv_[A-Za-z0-9]+).*$"
        "SWGL_ENTRY(\\1, \\2)\n" entry "${export}")
    string(APPEND entries "${entry}")
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SWGL_SOURCE}/swGL.def")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/PortableEntries.inc" CONTENT "${entries}")

add_library(swgl-portable STATIC ${swgl_core} "${SWGL_SOURCE}/Portable.cpp")
if(NOT CMAKE_CROSSCOMPILING)
    set_target_properties(swgl-portable PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()
target_compile_features(swgl-portable PUBLIC cxx_std_17)
target_include_directories(swgl-portable PUBLIC "${SWGL_SOURCE}" PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(swgl-portable PRIVATE SWGL_HEADLESS NOMINMAX)
if(swgl_simd STREQUAL "scalar")
    target_compile_definitions(swgl-portable PRIVATE SWGL_SCALAR)
elseif(NOT MSVC)
    target_compile_options(swgl-portable PRIVATE -msse4.1)
endif()
if(NOT MSVC)
    target_compile_options(swgl-portable PRIVATE -ffp-contract=off)
endif()
if(TARGET stm32-cm7-options)
    target_compile_definitions(swgl-portable PRIVATE SWGL_STM32_TOP_DOWN SWGL_SYNC_DRAW)
    target_link_libraries(swgl-portable PRIVATE stm32-cm7-options)
    target_compile_options(swgl-portable PRIVATE -O2)
endif()

# Keep the native Windows WGL driver as a separate reference target.
if(WIN32 AND MSVC AND NOT CMAKE_CROSSCOMPILING)
    add_library(swgl-static STATIC ${swgl_core}
        "${SWGL_SOURCE}/CommandPoisonPill.cpp" "${SWGL_SOURCE}/CommandSynchronize.cpp"
        "${SWGL_SOURCE}/DrawThread.cpp" "${SWGL_SOURCE}/Wiggle.cpp" "${SWGL_SOURCE}/Log.cpp")
    target_compile_features(swgl-static PUBLIC cxx_std_17)
    target_compile_definitions(swgl-static PRIVATE WIN32 NOMINMAX WIN32_LEAN_AND_MEAN)
    target_include_directories(swgl-static PUBLIC "${SWGL_SOURCE}")
    target_link_libraries(swgl-static PUBLIC gdi32 user32)
    add_library(swgl-reference SHARED "${SWGL_SOURCE}/Main.cpp" "${SWGL_SOURCE}/swGL.def")
    target_compile_definitions(swgl-reference PRIVATE WIN32 NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(swgl-reference PRIVATE swgl-static)
    set_target_properties(swgl-reference PROPERTIES OUTPUT_NAME OpenGL32
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/swgl-reference")
endif()
