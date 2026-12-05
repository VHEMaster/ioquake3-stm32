# Windows/SSE reference. The embedded backend is built separately when available.
set(SWGL_SOURCE "${THIRD_PARTY}/swGL/swGL")
file(GLOB SWGL_SOURCES CONFIGURE_DEPENDS "${SWGL_SOURCE}/*.cpp")
list(REMOVE_ITEM SWGL_SOURCES "${SWGL_SOURCE}/Main.cpp")
add_library(swgl-static STATIC ${SWGL_SOURCES})
target_compile_definitions(swgl-static PRIVATE WIN32 NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(swgl-static PUBLIC "${SWGL_SOURCE}")
target_link_libraries(swgl-static PUBLIC gdi32 user32)
# Build the reference DLL separately; do not replace the system OpenGL driver.
add_library(swgl-reference SHARED "${SWGL_SOURCE}/Main.cpp" "${SWGL_SOURCE}/swGL.def")
target_compile_definitions(swgl-reference PRIVATE WIN32 NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(swgl-reference PRIVATE swgl-static)
set_target_properties(swgl-reference PROPERTIES OUTPUT_NAME OpenGL32
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/swgl-reference")
