# Initial board smoke firmware

Uses the vendor startup, system source and internal-flash linker scripts from CubeH7 v1.13.1. CM7 and CM4 have independent architecture/FPU flags and separate RAM/flash regions.

This is deliberately a CMSIS-only smoke test, not the full board port. CM7 blinks LED1 (PI12) and both cores increment a debugger-visible heartbeat. No PLL reconfiguration, shared RAM, D-cache, SDRAM, QSPI, display, RTOS, or game engine is enabled. The direct SMPS supply define matches the original H747I-DISCO LL template. Actual hardware behavior and simultaneous startup must be verified.

Future board initialization must establish a deliberate CM7/CM4 boot handshake before changing clocks or accessing external memory.
