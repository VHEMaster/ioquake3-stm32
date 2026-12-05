"""Check the generated static VM linker fragments with the ARM toolchain."""
import os
import pathlib
import re
import subprocess
import tempfile


ROOT = pathlib.Path(__file__).resolve().parents[1]
MODULES = ("game", "cgame", "ui")
FLASH = range(0x08000000, 0x08100000)
ENGINE_RAM = range(0x20000000, 0x20020000)
VM_RAM = range(0xD0000000, 0xD1000000)


def run(*args):
    return subprocess.check_output(args, text=True)


def check():
    generator = ROOT / "Libraries/GameModules/StaticVmLinker.cmake"
    pathlib.Path("generate.cmake").write_text(
        f'include("{generator.as_posix()}")\n'
        'ioq3_static_vm_linker_script("vm" VM_RAM FLASH)\n'
    )
    run("cmake", "-P", "generate.cmake")

    pathlib.Path("firmware.ld").write_text("""ENTRY(_start)
MEMORY {
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 1024K
    RAM (rw) : ORIGIN = 0x20000000, LENGTH = 128K
    VM_RAM (rw) : ORIGIN = 0xD0000000, LENGTH = 16M
}
SECTIONS {
    .text : { *(.text .text.*) } > FLASH
    INCLUDE vm-data.ld
    .data : { *(.data .data.*) } > RAM AT> FLASH
    INCLUDE vm-bss.ld
    .bss (NOLOAD) : { *(.bss .bss.*) } > RAM
}
""")

    args = ("arm-none-eabi-gcc", "-mcpu=cortex-m7", "-mthumb", "-fdata-sections", "-c")
    for module in (*MODULES, "engine"):
        source = f"int {module}_data = 42; int {module}_bss;\n"
        if module == "engine":
            source += "void _start(void) {}\n"
        pathlib.Path(f"{module}.c").write_text(source)
        run(*args, f"{module}.c", "-o", f"{module}.o")
        if module != "engine":
            run("arm-none-eabi-ar", "rcs", f"libbaseq3-{module}.a", f"{module}.o")

    run(*args, "-DIOQ3_PLATFORM_STM32", "-I",
        str(ROOT / "ThirdParty/ioquake3/code"),
        str(ROOT / "Libraries/GameModules/static_vm_state.c"),
        "-o", "static_vm_state.o")

    run("arm-none-eabi-ld", "--fatal-warnings", "-T", "firmware.ld",
        "engine.o", "--whole-archive",
        *(f"libbaseq3-{module}.a" for module in MODULES),
        "--no-whole-archive", "-o", "layout.elf")
    output = run("arm-none-eabi-objdump", "-h", "layout.elf")
    sections = {}
    for line in output.splitlines():
        match = re.match(r"\s*\d+\s+(\S+)\s+([\da-f]+)\s+([\da-f]+)\s+([\da-f]+)", line)
        if match:
            sections[match[1]] = tuple(int(match[i], 16) for i in (2, 3, 4))

    for module in MODULES:
        size, vma, lma = sections[f".ioq3_{module}_data"]
        if size != 4 or vma not in VM_RAM or lma not in FLASH:
            raise RuntimeError(f"Bad data placement for {module}:\n{output}")
        size, vma, _ = sections[f".ioq3_{module}_bss"]
        if size != 4 or vma not in VM_RAM:
            raise RuntimeError(f"Bad BSS placement for {module}:\n{output}")

    for name in (".data", ".bss"):
        size, vma, _ = sections[name]
        if size != 4 or vma not in ENGINE_RAM:
            raise RuntimeError(f"VM state leaked into engine {name}:\n{output}")

    print("Static VM data templates are in flash, runtime state is in VM RAM.")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        os.chdir(directory)
        check()
