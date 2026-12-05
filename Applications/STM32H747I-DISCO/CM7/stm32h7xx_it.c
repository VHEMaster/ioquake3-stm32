#include <stdint.h>

#include "stm32h7xx.h"

typedef struct {
    uint32_t r0, r1, r2, r3, r12, lr, pc, xpsr;
} fault_frame_t;

volatile struct {
    uint32_t exception;
    uint32_t exc_return;
    uint32_t msp;
    uint32_t psp;
    uintptr_t frame_address;
    uint32_t cfsr;
    uint32_t hfsr;
    uint32_t bfar;
    uint32_t mmfar;
    uint32_t abfsr;
    uint32_t frame_valid;
    fault_frame_t frame;
} board_fault;

extern uint32_t _estack;
#ifdef IOQ3_STM32_GAME
extern uint32_t _sstack;
#else
extern uint32_t _ebss;
#endif

/* Keep the capture routine off the stack that faulted. */
static uint64_t fault_stack[64];
static uint64_t *const fault_stack_top __attribute__((used)) =
    fault_stack + sizeof(fault_stack) / sizeof(fault_stack[0]);

static void board_fault_capture(const volatile fault_frame_t *frame, uint32_t exc_return,
                                uint32_t msp, uint32_t psp)
    __attribute__((used, noinline, noreturn));

static void board_fault_capture(const volatile fault_frame_t *frame, uint32_t exc_return,
                                uint32_t msp, uint32_t psp)
{
    const uintptr_t address = (uintptr_t)frame;
#ifdef IOQ3_STM32_GAME
    const uintptr_t stack_bottom = (uintptr_t)&_sstack;
#else
    const uintptr_t stack_bottom = (uintptr_t)&_ebss;
#endif
    const uint32_t cfsr = SCB->CFSR;
    board_fault.exception = __get_IPSR();
    board_fault.exc_return = exc_return;
    board_fault.msp = msp;
    board_fault.psp = psp;
    board_fault.frame_address = address;
    board_fault.cfsr = cfsr;
    board_fault.hfsr = SCB->HFSR;
    board_fault.bfar = SCB->BFAR;
    board_fault.mmfar = SCB->MMFAR;
    board_fault.abfsr = SCB->ABFSR;
    board_fault.frame_valid = 0U;

    if ((cfsr & (SCB_CFSR_MSTKERR_Msk | SCB_CFSR_STKERR_Msk)) == 0U &&
        address >= stack_bottom && address <= (uintptr_t)&_estack - sizeof(*frame) &&
        (address & 7U) == 0U) {
        board_fault.frame = *frame;
        board_fault.frame_valid = 1U;
    }

    for (;;) {
    }
}

void HardFault_Handler(void) __attribute__((naked, noreturn));

void HardFault_Handler(void)
{
    __asm volatile (
        "mrs r2, msp\n"
        "mrs r3, psp\n"
        "mov r1, lr\n"
        "tst r1, #4\n"
        "ite eq\n"
        "moveq r0, r2\n"
        "movne r0, r3\n"
        "ldr r12, =fault_stack_top\n"
        "ldr r12, [r12]\n"
        "msr msp, r12\n"
        "b board_fault_capture\n"
    );
}

void MemManage_Handler(void) __attribute__((alias("HardFault_Handler"), noreturn));
void BusFault_Handler(void) __attribute__((alias("HardFault_Handler"), noreturn));
void UsageFault_Handler(void) __attribute__((alias("HardFault_Handler"), noreturn));
