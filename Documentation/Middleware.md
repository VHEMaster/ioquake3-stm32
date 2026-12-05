# Middleware build targets

Use the separately imported FatFs, FreeRTOS and LwIP packages. The `stm32-middleware` build target compiles all three as CM7 archives. CM7 links FatFs for the SD probe. FreeRTOS and LwIP are compiled separately.

FatFs: R0.16, code page 437, long file names on the caller stack, writable FAT volume, no RTC until a board time source is integrated. The CM7 probe links a read-only polling SDMMC driver and reads `/ioquake3/baseq3/default.cfg`. Engine filesystem integration and the writable SD path are pending.

FreeRTOS: Cortex-M7 r0p1 GCC port, heap_4, initial 32 KiB heap. Separate application startup and interrupt integration are required; the current smoke firmware owns SysTick.

LwIP: initial IPv4 raw API/NO_SYS build, with DHCP and Ethernet support. Ethernet MAC/PHY driver, timer source and network integration remain to be implemented. The initial NO_SYS choice is not a final networking architecture.
