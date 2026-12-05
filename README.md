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
datapack/         baseq3.zip and missionpack.zip (Git LFS)
cmake/            ARM GCC toolchain
.vscode/          build tasks and debugger configurations
```

There are no Git submodules. The source folders are normal tracked Git files. Keep the separately vendored FatFs, FreeRTOS and LwIP instead of Cube middleware duplicates.

## 1. Clone without downloading the game assets

Windows PowerShell:

```powershell
$env:GIT_LFS_SKIP_SMUDGE = '1'
git clone https://github.com/VHEMaster/ioquake3-stm32.git
Remove-Item Env:GIT_LFS_SKIP_SMUDGE
cd ioquake3-stm32
git switch dev/ai/project-infrastructure-current
```

Git LFS is only needed when you explicitly want the data archives.

## 2. Windows desktop tools

Install:
- [Visual Studio Code](https://code.visualstudio.com/).
- [Visual Studio 2022 Build Tools](https://visualstudio.microsoft.com/downloads/) with Desktop development with C++ (MSVC x64 compiler, MASM and Windows SDK).
- [CMake](https://cmake.org/download/) 3.25 or newer.
- [Ninja](https://ninja-build.org/) on PATH.
- Git and optionally Git LFS.

Open **x64 Native Tools Command Prompt for VS 2022** or Developer PowerShell with x64 MSVC activated. Confirm `cl`, `cmake --version` and `ninja --version` are available. Open the repo with `code .` from that shell. Install the recommended C/C++, CMake Tools and Cortex-Debug extensions.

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

The latter builds the Windows/SSE swGL library and reference OpenGL32.dll in build/host-debug/swgl-reference. It is not yet integrated with the SDL OpenGL backend; do not replace the system OpenGL DLL. Static game archives are compile-only until their duplicate global symbols are isolated.

## 3. Prepare game data and run on PC

If your local checkout already contains the actual ZIPs, skip LFS pull. Otherwise explicitly download them:

```powershell
git lfs pull --include="datapack/*.zip"
.\Scripts\Prepare-Assets.ps1 -Destination build/host-debug/desktop/Debug
```

Select **Desktop baseq3 (Debug)** or **Desktop missionpack (Debug)** in VS Code Run and Debug and press F5. The launch configurations select native game DLLs and non-pure local play, with writable files under appdata. The reference build permits loose files via a dedicated option; it still contains the ZIP loader and QVM interpreter. It is not compatible with all pure-server workflows.

### Desktop static baseq3

Select **Desktop static baseq3 Debug** in CMake Tools or run:

```powershell
cmake --preset host-static-debug
cmake --build --preset host-static-debug
ctest --preset host-static-debug
```

This build uses the same GL1 engine with `qagame`, `cgame` and `ui` linked into the executable. The static VM dispatcher supports baseq3 and bypasses module DLLs and QVMs. It uses each module's normal shutdown and init calls on map restart. Module C statics live for the process lifetime. The desktop filesystem retains ZIP/PK3 support.

With the game archives already available, prepare assets and launch on Windows:

```powershell
.\Scripts\Prepare-Assets.ps1 -BaseOnly -Destination build/host-static-debug/desktop/Debug
Push-Location build/host-static-debug/desktop/Debug
.\ioquake3.exe +set sv_pure 0 +set fs_homepath appdata
Pop-Location
```

The asset-free test checks dispatcher selection, packed syscalls, nested calls and separate mutable parser state. Playing a map requires the baseq3 assets.

## 4. STM32H747I-DISCO tools

Install [STM32CubeCLT](https://www.st.com/en/development-tools/stm32cubeclt.html) or Arm GNU Toolchain (arm-none-eabi-gcc/g++/gdb/objcopy/size) plus the ST-LINK GDB server and [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html). Install the ST-LINK USB driver if needed. Add the toolchain bin and STM32CubeProgrammer bin directories to PATH before opening VS Code. Use Arm GNU Toolchain 13.x or a supported newer release, including newlib/nano and nosys specs.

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

The vendor startup/system/linker files are from CubeH7 v1.13.1. The smoke firmware increments debugger-visible heartbeat variables on each core and blinks LED1 through HAL/BSP on CM7. It does not initialize SDRAM, QSPI, LCD or FreeRTOS yet. The separate middleware archive build is:

```powershell
cmake --build --preset stm32-middleware
```

Use VS Code **STM32 CM7 (ST-LINK)** or **STM32 CM4 (ST-LINK)** to debug a core. Cortex-Debug can locate CubeCLT or CubeIDE tools automatically; if not, set armToolchainPath, serverpath and stm32cubeprogrammer in the corresponding local launch configuration. Simultaneous dual-core debugging is not validated.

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
    missionpack/
```

The game folders contain extracted assets (not PK3 files). The appdata folder holds user-writable files.

```powershell
.\Scripts\Prepare-Assets.ps1 -Destination E:\ioquake3
```

Replace E: with the actual SD card drive. The script does not automatically retrieve LFS content. No assets are included in compiled firmware.

## 6. Vendor drivers

The trimmed CubeH7 source tree includes CMSIS for STM32H747XI, the STM32H7 HAL, the STM32H747I-DISCO BSP and the components used by that board. The build uses the board's GNU startup and linker scripts. The CM7 smoke image links the HAL core, GPIO, EXTI, flash, RCC, Cortex and the board LED driver. External memory initialization is part of the next startup stage.

## References and status

- [ioquake3](https://github.com/ioquake/ioq3)
- [swGL](https://github.com/h0MER247/swGL)
- [STM32CubeH7 v1.13.1](https://github.com/STMicroelectronics/STM32CubeH7/tree/v1.13.1)
- [CMake Presets](https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html)
- [Cortex-Debug launch attributes](https://github.com/Marus/cortex-debug/blob/master/debug_attributes.md)

See [architecture](Documentation/Architecture.md), [asset layout](Documentation/Assets.md) and [middleware](Documentation/Middleware.md). Build and hardware status must be established by actual build logs and board tests; configuration files alone are not evidence of a working firmware.

Upstream license and copyright files are retained. Original commercial game assets are not part of the open-source engine license.
