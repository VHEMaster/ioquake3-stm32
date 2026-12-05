# Architecture and build stages

The repository is a single project with vendored sources (no submodules). Source trees are shared by independent static-library targets, not copied per target. The desktop upstream build remains isolated because its CMake code uses CMAKE_SOURCE_DIR.

## Current targets

- ioq3-desktop: native desktop reference using original GL1 and DLL game modules for baseq3 and missionpack.
- qagame-static, cgame-static, ui-static and three missionpack variants: independent compile-only archives. Static symbol isolation and VM dispatch are not implemented yet.
- swgl-static / swgl-reference: original Windows/SSE implementation and reference DLL; not an ARM port and not yet connected to ioq3-desktop.
- ioq3-CM7 / ioq3-CM4: internal-flash smoke firmware. CM7 sets the board clock and initializes and smoke-tests SDRAM and QSPI using HAL and BSP. CM4 uses CMSIS.
- fatfs-static, freertos-static, lwip-static: independent ARM archives, not yet linked.
- platform-smoke: native host CTest sanity test.

## Intended stages

1. Validate host and board build infrastructure on Windows and real hardware.
2. Validate the CM7 board clock, SDRAM, MPU, data cache and QSPI startup on the STM32H747I-DISCO.
3. Isolate all conflicting native game module symbols, preserve independent state, replace QVM and dynamic loading.
4. Introduce host/STM32 platform contracts, remove archive reading on embedded builds, implement FatFs loose-file backend.
5. Introduce scalar swGL implementation with SSE reference comparisons on host.
6. Link engine, renderer, modules and platform on STM32. Profile actual memory and speed before optimizing.
7. Add display, input, audio and LwIP Ethernet integration incrementally.

No code or game data is allocated in SDRAM or QSPI by the current smoke firmware.
