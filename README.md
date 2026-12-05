# ioquake3-stm32

Embedded id Tech 3 port targeting the stock STM32H747I-DISCO (STM32H747XI, 32 MiB SDRAM, 800x480 LCD), with a separate desktop reference and testing environment.

**Status:** initial infrastructure. The desktop reference builds the upstream engine with native dynamic game libraries; the embedded application is a dual-core smoke test, not a playable STM32 port. The static game and middleware targets are separate archives; they are not yet linked into the final engine.

## Repository layout

```text
ThirdParty/       ioquake3, swGL, FatFs, FreeRTOS, LwIP, trimmed STM32CubeH7
Libraries/        independent static library build targets
Platform/         portable contracts and host/STM32 adapters
Applications/     Desktop and STM32H747I-DISCO (CM7/CM4)
Tests/            host tests
Scripts/          PowerShell asset and programming tools
Documentation/    architecture, assets, middleware
datapack/         local PK3 input for baseq3 and missionpack
cmake/            ARM GCC toolchain
.vscode/          build tasks and debugger configurations
```

There are no Git submodules. The source folders are normal tracked Git files. Keep the separately vendored FatFs, FreeRTOS and LwIP instead of Cube middleware duplicates.

## 1. Clone the repository

Windows PowerShell:

```powershell
git clone --branch dev/ai/project-infrastructure-current https://github.com/VHEMaster/ioquake3-stm32.git
cd ioquake3-stm32
```

Game data comes from your own Quake III Arena and optional Team Arena installations. See [Prepare game data](#3-prepare-game-data-and-run-on-pc).

## 2. Windows desktop tools

Install:
- [Visual Studio Code](https://code.visualstudio.com/).
- [Visual Studio 2022 Build Tools](https://visualstudio.microsoft.com/downloads/) with Desktop development with C++ (MSVC x64 compiler, MASM and Windows SDK).
- [CMake](https://cmake.org/download/) 3.25 or newer.
- [Ninja](https://ninja-build.org/) on PATH.
- Git.

Open **x64 Native Tools Command Prompt for VS 2022** or Developer PowerShell with x64 MSVC activated. Confirm `cl`, `cmake --version` and `ninja --version` are available. Open the repo with `code .` from that shell. Install the recommended C/C++ and CMake Tools extensions.

Select **Desktop Debug** via CMake: Select Configure Preset, then Configure and Build, or use:

```powershell
cmake --preset host-debug
cmake --build --preset host-debug
ctest --preset host-debug
```

The reference executable and native game DLLs are expected in `build/host-debug/desktop/Debug/`. The bundled SDL2 is used by the original upstream Windows build; no external SDL installation is expected. For an optimized build, select host-release. The original ioquake3 CMake project is invoked as an isolated nested build (its own compile_commands.json is in build/host-debug/desktop).

Optional independent targets:

```powershell
cmake --build --preset host-game-modules
cmake --build --preset host-swgl
```

The latter builds the Windows swGL library and reference OpenGL32.dll in build/host-debug/swgl-reference. It is not yet integrated with the SDL OpenGL backend; do not replace the system OpenGL DLL. Static game archives are compile-only until their duplicate global symbols are isolated.

## 3. Prepare game data and run on PC

Copy the original `.pk3` files, including installed patch packs, from your game installation:

| Installation files | Local input directory |
| --- | --- |
| Quake III Arena `baseq3/*.pk3` | `datapack/baseq3/` |
| Team Arena `missionpack/*.pk3` | `datapack/missionpack/` |

Keep the original filenames. The script extracts the packs in filename order
so later packs override files from earlier packs. It writes loose files to
`baseq3/` and `missionpack/` under the destination and preserves `appdata/`.

From the repository root, prepare Quake III Arena for the desktop build:

```powershell
.\Scripts\Prepare-Assets.ps1 -BaseOnly -Destination build/host-debug/desktop/Debug
```

Omit `-BaseOnly` to prepare both games. To use a different input folder, pass
`-Source` a directory with the same `baseq3/` and `missionpack/` layout.

Select **Desktop baseq3 (Debug)** or **Desktop missionpack (Debug)** in VS Code Run and Debug and press F5. The launch configurations select native game DLLs and non-pure local play, with writable files under appdata. The reference build permits loose files via a dedicated option; it still contains the ZIP loader and QVM interpreter. It is not compatible with all pure-server workflows.

### Desktop static baseq3

In VS Code, run **Prepare static baseq3 assets** from Tasks if the static build directory needs game data, then choose **Desktop static baseq3 (Debug)** in Run and Debug and press F5. The launch task configures and builds `host-static-debug` before starting the executable.

For a terminal build and test, run:

```powershell
cmake --preset host-static-debug
cmake --build --preset host-static-debug
ctest --preset host-static-debug
```

This build uses the same GL1 engine with `qagame`, `cgame` and `ui` linked into the executable. The static VM dispatcher supports baseq3 and bypasses module DLLs and QVMs. The VM dispatcher restores each module's writable image before first use, after a free/recreate cycle and between shutdown and init on map restart. It zeroes the module's BSS and restores its initialized data, including relocated pointers captured before any module runs. An already active module keeps its state when acquired again.

The STM32 linker fragments for a future static game build require a `VM_RAM` region and a `FLASH` region. Include `static-baseq3-vm-data.ld` and `static-baseq3-vm-bss.ld` inside the firmware's `SECTIONS`, before the ordinary `.data` and `.bss` rules. The firmware reset path uses the flash load addresses directly. The current CM7 collision probe has no game VM. The desktop filesystem retains ZIP/PK3 support. Servers started by this preset use `sv_pure 0`, including when a map is launched from the menu.

With your PK3 files in `datapack/baseq3/`, run these commands from the repository root. The asset script resolves a relative `-Destination` from the current PowerShell location.

```powershell
.\Scripts\Prepare-Assets.ps1 -BaseOnly -Destination build/host-static-debug/desktop/Debug
Push-Location build/host-static-debug/desktop/Debug
.\ioquake3.exe +set sv_pure 0 +set fs_homepath appdata
Pop-Location
```

The asset-free test checks dispatcher selection, packed syscalls, nested calls and separate mutable parser state. Playing a map requires the baseq3 assets.

### Desktop renderer builds

Use one preset for both generation and build. The executable and any renderer module are in the corresponding preset's `build/<preset>/desktop` output.

| Preset | Graphics | Game modules and renderer |
| --- | --- | --- |
| `host-debug` | System OpenGL GL1 | Dynamic |
| `host-static-debug` | System OpenGL GL1 | Static baseq3 |
| `host-swgl-debug` | swGL through SDL | Dynamic |
| `host-static-swgl-debug` | swGL through SDL | Static baseq3 |

The portable swGL library uses the same scalar rasterizer on desktop and STM32. On Windows the standalone WGL reference is still available via the `host-swgl` build preset.

## 4. STM32H747I-DISCO tools

### Build and debug in STM32CubeIDE

Use [STM32CubeIDE 2.0 or later](https://www.st.com/en/development-tools/stm32cubeide.html) with CMake 3.30.8 or later. Select the STM32 MCU ARM GCC toolchain in the import wizard so CubeIDE adds its compiler to PATH for the build.

1. Open **File → STM32 Project Create/Import → Import STM32 Project** and choose the existing CMake source option. Use the repository root containing `CMakeLists.txt` and `CMakePresets.json` as the source directory. For the first debug session, choose `STM32H747XIH6` and **Cortex-M7**.
2. In **Project Properties → C/C++ Build → CMake Settings**, select the preset **STM32H747I-DISCO Debug** (`stm32-debug`). Use **Project → Build Project**. The preset builds both ELF files.
3. Open **Debug Configurations → STM32 C/C++ Application** and create a configuration for the imported project. In **Main**, select `build/stm32-debug/ioq3-CM7.elf` from the repository. In **Debugger**, select **ST-LINK (ST-LINK GDB server)** and **SWD**, with access port **AP0** if the port is set manually. Leave image download enabled and set the startup breakpoint to `main`. Click **Debug**.

For a CM4 session, use `build/stm32-debug/ioq3-CM4.elf` and access port **AP3**. See [AN5286](https://www.st.com/resource/en/application_note/an5286-stm32h7x5x7-dualcore-microcontroller-debugging-stmicroelectronics.pdf) for the order and reset settings for debugging both cores together.

### swGL triangle on CM7

In CubeIDE, select **STM32H747I-DISCO swGL Triangle** (`stm32-swgl-demo`), build, and debug `build/stm32-swgl-demo/ioq3-CM7.elf`. This preset runs the regular board startup and console, then draws a rotating triangle moving left and right. It uses the same swGL rasterizer as desktop, compiled with scalar four-lane operations. A 400 × 240 frame is presented to the 800 × 480 RGB565 LCD. The demo requires no game data. The ARM toolchain needs its target C++ runtime, including the newlib-nano variant.

### Index sources for a single core in STM32CubeIDE

A two-core build can compile shared sources with two sets of definitions. The `stm32-smoke-debug` preset, for example, compiles `board_smoke.c` twice. Each compilation uses the definitions for its own core. The CubeIDE indexer uses a single set of settings per source file in a given configuration.

Use the corresponding preset under **Project Properties → C/C++ Build → CMake Settings** and build the project to generate the matching database.

| Core | CMake preset | Compilation database |
| --- | --- | --- |
| CM7 | `stm32-cm7-debug` | `build/stm32-cm7-debug/compile_commands.json` |
| CM4 | `stm32-cm4-debug` | `build/stm32-cm4-debug/compile_commands.json` |

Under **C/C++ General → Preprocessor Include Paths, Macros etc. → Providers**, enable **CDT GCC Build Output Parser** and **Compilation Database Parser**. Select **CDT GCC Build Output Parser** as the build parser for **Compilation Database Parser** and point it at the database for that core. Apply the changes and use **Index → Rebuild** on the project.

If you debug from a single-core preset, select the ELF in the same build directory. For a build or flash of both cores, use `stm32-debug`.

### Command-line build and flash

Install [STM32CubeCLT](https://www.st.com/en/development-tools/stm32cubeclt.html) or Arm GNU Toolchain (arm-none-eabi-gcc/g++/gdb/objcopy/size) plus the ST-LINK GDB server and [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html). Install the ST-LINK USB driver if needed. Add the toolchain bin and STM32CubeProgrammer bin directories to PATH for command-line use. Use Arm GNU Toolchain 13.x or a supported newer release, including newlib/nano and nosys specs.

Check:

```powershell
arm-none-eabi-gcc --version
arm-none-eabi-gdb --version
STM32_Programmer_CLI --version
cmake --preset stm32-debug
cmake --build --preset stm32-debug
```

This builds both independent images:
- build/stm32-debug/ioq3-CM7.elf/.bin/.map (internal flash bank 1, 0x08000000)
- build/stm32-debug/ioq3-CM4.elf/.bin/.map (internal flash bank 2, 0x08100000)

The `stm32-debug`, `stm32-cm7-debug` and `stm32-cm4-debug` presets build the application firmware. On CM7 the application starts HAL and the board clocks, configures the MPU and external memory, enables the caches, starts the LCD and joystick, and mounts the microSD with FatFs. The SD volume remains mounted. Inspect `board_startup_stage`, `board_startup_status` and `board_storage_status` in CubeIDE. With a valid FAT card, startup reaches `BOARD_STARTUP_RUNNING` with `board_storage_status == FR_OK`.

The LCD scans an 800 × 480 RGB565 framebuffer from the first MiB of SDRAM. The remaining 31 MiB is available through `board_game_memory`. CM4 starts from its own image and waits for its application role. The base firmware stops after board initialization.

Use `stm32-smoke-debug` for the separate board diagnostics described below. The middleware archive build is:

### Run ioquake3 on CM7

Select **STM32H747I-DISCO ioquake3** (`stm32-game`) in CubeIDE. From a configured ARM toolchain terminal the equivalent build is:

```powershell
cmake --preset stm32-game
cmake --build --preset stm32-game
```

Put the extracted game data in `ioquake3/baseq3` on the FAT microSD. The port needs `default.cfg`, the game assets, and the map selected by the server or the default local map `maps/q3dm17.bsp`. Use the [microSD preparation command](#5-sd-card-layout) or copy the loose baseq3 data prepared for the desktop build.

Both CM7 game presets use a 512 KiB stack in AXI SRAM for the large ioquake3 map-loading workspaces.

CM7 enables I-cache and D-cache after initializing the external memory and its MPU regions. The first 1 MiB of SDRAM holds the LCD framebuffer and is non-cacheable for LTDC and DMA2D. The remaining SDRAM uses write-back caching for game data. QSPI is cacheable and read-only, with instruction execution enabled in the first 8 MiB in the XIP preset.

Debug or program `build/stm32-game/ioq3-CM7.elf` with ST-LINK through AP0. The ELF uses flash in both banks and leaves the first 128 KiB sector of bank 2 for the current CM4 image. Use the ELF with sector erase so the programmer skips that sector. Option bytes stay at their existing settings.

The firmware shows the LCD console during initialization, waits for DHCP before initializing ioquake3 and falls back to a local `q3dm17` game if DHCP is unavailable. swGL renders at 400 × 240 and presents on the 800 × 480 LCD. The touchscreen and CM7 board buttons provide game input. The game can play RoQ cinematics from the SD card. Game audio uses the headphone jack (CN11). RoQ video plays without audio on STM32. Bots are disabled in the default local game. Check `board_game_stage == BOARD_GAME_PLAYING` and an increasing `board_game_frames` in CubeIDE. On a fatal engine error, inspect `board_game_error` or read the message on the LCD.

Game memory uses the ioquake3 zone and hunk as well as the Newlib heap in SDRAM. The zone and Newlib both reuse freed allocations, while the hunk retains level data until it is cleared. The RoQ decoder allocates its frame buffers, codebooks and file workspace from the SDRAM heap when playback starts and frees them when the last cinematic closes.

#### Play on a LAN server

On a factory-configured MB1248, PC1 is routed to the digital microphone. To
route it to the Ethernet PHY's MDC input, close SB8 and open SB21 as shown in
[UM2411, section 6.7, table 5](https://www.st.com/resource/en/user_manual/dm00504240-discovery-kit-with-stm32h747xi-mcu-stmicroelectronics.pdf).
This driver polls the PHY, so SB17 and R87 can stay at their default settings.

Connect the board's Ethernet jack to a network with a DHCP server. On the server
use the same baseq3 assets and protocol as the board build. Use `sv_pure 0` for
the STM32 loose-file data pack. For example:

```sh
ioq3ded +set dedicated 1 +set net_port 27965 +set sv_pure 0 +map q3dm17
```

Before initializing the engine, the firmware polls Ethernet and waits up to
10 seconds for DHCP. With a lease it queues `connect 10.73.2.226:27965` after
engine initialization. If Ethernet initialization fails or DHCP times out, it
queues `map q3dm17` instead. The STM32 transport uses IPv4 addresses.
The engine prints the DHCP address after startup when a lease was obtained.
In the debugger, `board_ethernet_status` exposes the initialization code, PHY
identifier and link, DHCP start result, and Ethernet frame counters.
An initialization code of `-2` means the LAN8742A did not respond with its expected ID.

### CM7 touchscreen controls

The overlay appears during a match. Start a drag inside the left circle to
move. A thumb appears inside the circle during a drag and disappears on
release. The rest of the screen is the aim surface, except the fire and jump
(Space) buttons stacked near the right edge. Hold either action button and drag
to aim while the left thumb moves. The FT6x06 tracks two simultaneous contacts.
Use the board joystick in menus.

The firmware polls the touch controller every 8 ms using the I2C4 interrupts.
Movement uses two joystick axes. Aim uses relative mouse movement, so a
stationary finger leaves the view still. Adjust it with the normal
`sensitivity`, `m_yaw` and `m_pitch` cvars. The fire button defaults to `JOY31` bound to
`+attack` when that key has no binding. The alpha overlay uses the second LTDC
layer. It uses 422,400 bytes in a dedicated 512 KiB non-cacheable region at the
end of SDRAM. The movement thumb updates during vertical blanking, independently
of the game frame rate.
In CubeIDE, `board_touch_status == 1` means the controller responded with its
expected ID. `board_touch_debug` reports the I2C address, chip ID, received
reports, raw coordinates and transfer errors. `board_touch_overlay_errors`
counts failed overlay redraws.

### CM7 headphone audio

Set `IOQ3_STM32_AUDIO_ENABLED` to `0` in `Applications/STM32H747I-DISCO/CM7/board_audio_config.h` to build without audio. It defaults to `1`.

The WM8994 codec receives 16-bit stereo PCM at 16 kHz from SAI1 over circular DMA. The ring uses spare space in the non-cacheable LCD reservation, and the default 1000 ms costs 64,000 bytes. Pass `-DIOQ3_STM32_AUDIO_BUFFER_MS=1500` to the game CMake preset to change the duration, or edit the default in `Applications/STM32H747I-DISCO/CM7/board_audio_config.h`. Supported values are 100–2000 ms. The sample cache is capped at 768 KiB and only one raw stream is reserved for music.

In CubeIDE, inspect `board_audio_underruns` and `board_audio_dma_errors`. The game thread supplies new samples. A stall longer than the buffered audio can still cause an underrun.

### Execute the game from QSPI

The `stm32-game-qspi` preset places the engine and the three baseq3 modules in QSPI at `0x90000000`. The boot code, board drivers, and swGL stay in internal flash bank 1. Mutable game state and the heap use SDRAM, and the game reads the same microSD data.

```powershell
cmake --preset stm32-game-qspi
cmake --build --preset stm32-game-qspi
```

To program from CubeIDE, open the CM7 **STM32 C/C++ Application** debug configuration and select `build/stm32-game-qspi/ioq3-CM7.elf`. In **Debugger**, use **ST-LINK (ST-LINK GDB server)** over SWD with access port AP0 and add the `MT25TL01G_STM32H747I-DISCO.stldr` external loader. Keep **Enabled** checked and **Initialize** unchecked. In **Startup → Load Image and Symbols**, keep **Download** and **Load symbols** checked for the QSPI ELF. Start with a breakpoint at `main`. The firmware enables QSPI memory mapping before calling the engine. See [ST UM2609](https://www.st.com/resource/en/user_manual/um2609-stm32cubeide-user-guide-stmicroelectronics.pdf#page=161) for the external loader settings.

For direct programming with STM32CubeProgrammer, connect over ST-LINK SWD and enable the same external loader. See [ST UM3008](https://www.st.com/resource/en/user_manual/dm00871566-.pdf#page=7) for loader selection. The build writes three programming files to `build/stm32-game-qspi`:

| File | Flash address |
| --- | --- |
| `ioq3-CM7.hex` | Internal Flash and QSPI, addresses embedded |
| `ioq3-CM7-internal.hex` | Internal Flash, addresses embedded |
| `ioq3-CM7-qspi.bin` | QSPI, enter `0x90000000` as the start address |

To verify QSPI independently, program `ioq3-CM7-qspi.bin` with **Verify programming** enabled and check that the first four bytes at `0x90000000` are `49 4F 51 33`. Then program `ioq3-CM7-internal.hex` from the same build and reset the board. Use sector erase. In CubeIDE, use the matching ELF for symbols and clear **Download** in the debug configuration's **Startup** tab when the board has already been programmed. The board configures QSPI memory mapping before calling the engine.

```powershell
cmake --build --preset stm32-middleware
```

To program both internal-flash images (or use the Flash both STM32 cores task):

```powershell
.\Scripts\Flash-Stm32.ps1 -Core both
```

This overwrites the existing firmware in both flash banks. Check boot option bytes if the second core is disabled; the script does not change option bytes.

## 5. SD card layout

```text
SD:/
  ioquake3/
    appdata/
    baseq3/
    missionpack/  (optional)
```

The game folders contain extracted assets (not PK3 files). The CM7 client reads and writes `ioquake3/appdata/baseq3/q3config.cfg` on the microSD. The STM32 build uses a 14 MiB hunk and a 2 MiB zone when loading configurations from this directory.

```powershell
.\Scripts\Prepare-Assets.ps1 -BaseOnly -Destination E:\ioquake3
```

Replace `E:` with the actual SD card drive. Use your local `datapack/baseq3/` input. The firmware reads the extracted files from the SD card.

## 6. Vendor drivers

The trimmed CubeH7 source tree includes CMSIS for STM32H747XI, the STM32H7 HAL, the STM32H747I-DISCO BSP and the components used by that board. The build uses the board's GNU startup and linker scripts. CM7 uses the board BSP for LED1, 32 MiB SDRAM at `0xD0000000` and 128 MiB QSPI at `0x90000000`. The firmware uses a 100 MHz SDRAM clock and starts QSPI in STR at 32 MHz. The MPU marks both windows non-cacheable and execute-never. QSPI is read-only through the mapped window.

In the `stm32-smoke-debug` build, when startup completes, `board_smoke_stage` is `BOARD_SMOKE_READY` (2), `board_smoke_status` is zero and LED1 blinks. A failure after LED initialization leaves LED1 on and the debugger shows the failed stage and status. For a data mismatch inspect `board_smoke_memory_failure`. An unexpected flash ID is visible in `board_smoke_qspi_id`.

With a FAT-formatted microSD card inserted at boot, CM7 tries to read up to 64 bytes from `/ioquake3/baseq3/default.cfg` through FatFs and SDMMC polling. Inspect `board_smoke_sd` for the probe stage, BSP status, FatFs status and bytes read. A missing card or file does not stop the heartbeat. The probe opens the file read-only and unmounts the volume after the check.

After mounting the card, the same probe selects the first `.bsp` in `/ioquake3/baseq3/maps` and calls the ioquake3 collision loader with the FatFs-backed `FS_ReadFile`. The CM7 probe uses SDRAM for the BSP file, loaded collision data and temporary patch geometry. It unmounts after loading. Inspect `board_smoke_map` for the selected path, file result, byte count, checksum, models, clusters and error text. A stage of `3` (`IOQ3_MAP_READY`) means the collision loader finished. Without a map, the storage probe completes and the heartbeat continues.

The SDRAM smoke check writes two patterns to the start, end and power-of-two word offsets and waits for refresh before each readback. The QSPI check reads the JEDEC manufacturer byte and compares indirect and mapped reads at the start and near the end of the flash. The final 32 bytes are outside the mapped check due to STM32H747 erratum ES0445 §2.8.4. It performs no erase or program operation.

## References and status

- [ioquake3](https://github.com/ioquake/ioq3)
- [swGL](https://github.com/h0MER247/swGL)
- [STM32CubeH7 v1.13.1](https://github.com/STMicroelectronics/STM32CubeH7/tree/v1.13.1)
- [CMake Presets](https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html)
- [Microsoft C/C++ launch configuration](https://code.visualstudio.com/docs/cpp/launch-json-reference)
- [ST-LINK GDB server user manual](https://www.st.com/resource/en/user_manual/um2576-stm32cubeide-stlink-gdb-server-stmicroelectronics.pdf)
- [Using CMake in STM32CubeIDE (AN5952)](https://www.st.com/resource/en/application_note/an5952-how-to-use-cmake-in-stm32cubeide-stmicroelectronics.pdf)

See [architecture](Documentation/Architecture.md), [asset layout](Documentation/Assets.md) and [middleware](Documentation/Middleware.md). Build and hardware status must be established by actual build logs and board tests; configuration files alone are not evidence of a working firmware.

Upstream license and copyright files are retained. Original commercial game assets are not part of the open-source engine license.

