# Do not include upstream Filelists.cmake: it writes generated files into
# the source tree and requires removed Doxygen inputs.
set(LWIP_ROOT "${THIRD_PARTY}/LwIP")
file(GLOB LWIP_CORE CONFIGURE_DEPENDS "${LWIP_ROOT}/src/core/*.c" "${LWIP_ROOT}/src/core/ipv4/*.c")
add_library(lwip-static STATIC EXCLUDE_FROM_ALL ${LWIP_CORE}
    "${LWIP_ROOT}/src/netif/ethernet.c")
target_include_directories(lwip-static PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Config"
    "${LWIP_ROOT}/src/include"
    "${LWIP_ROOT}/system")
target_link_libraries(lwip-static PRIVATE stm32-cm7-options)
