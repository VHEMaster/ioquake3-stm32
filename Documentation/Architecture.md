# Architecture and build stages

The repository is a single project with vendored sources (no submodules). Source trees are shared by independent static-library targets, not copied per target. The desktop upstream build remains isolated because its CMake code uses CMAKE_SOURCE_DIR.

## Current targets

- ioq3-desktop: native desktop reference using GL1. The default preset uses loadable baseq3 and missionpack modules. The host-static-debug preset links the three baseq3 modules with a static VM dispatcher.
- qagame-static, cgame-static, ui-static and three missionpack variants: independent compile-only archives. The static desktop preset uses its own isolated baseq3 archives.
- swgl-static / swgl-reference: original Windows/SSE implementation and reference DLL; not an ARM port and not yet connected to ioq3-desktop.
- ioq3-CM7 / ioq3-CM4: internal-flash smoke firmware. CM7 sets the board clock and initializes and smoke-tests SDRAM and QSPI using HAL and BSP. CM4 uses CMSIS.
- fatfs-static, freertos-static, lwip-static: independent ARM archives, not yet linked.
- platform-smoke: native host CTest sanity test.

## Intended stages

1. Validate host and board build infrastructure on Windows and real hardware.
2. Validate the CM7 board clock, SDRAM, MPU, data cache and QSPI startup on the STM32H747I-DISCO.
3. Validate a local match and map restart with the statically linked desktop baseq3 engine and game assets.
4. Introduce host/STM32 platform contracts, remove archive reading on embedded builds, implement FatFs loose-file backend.
5. Introduce scalar swGL implementation with SSE reference comparisons on host.
6. Link engine, renderer, modules and platform on STM32. Profile actual memory and speed before optimizing.
7. Add display, input, audio and LwIP Ethernet integration incrementally.

The CM7 storage probe opens loose baseq3 assets through FatFs and loads BSP collision data into SDRAM using the same collision loader as the desktop engine. QSPI is available as read-only mapped storage. The embedded renderer and game loop are pending.

On STM32H747I-DISCO, the CM7 storage probe reached `IOQ3_MAP_READY` with `file_status = 0` for `maps/pro-q3dm13.bsp`. The probe read 3,645,916 bytes and reported 2,004 clusters and 4 inline models. Its checksum, `2098328213`, matched `sv_mapChecksum` for the same map in the Windows desktop build.
