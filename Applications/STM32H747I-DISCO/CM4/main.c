#ifdef IOQ3_BOARD_SMOKE
#include "board_smoke.h"
#else
#include "stm32h7xx.h"
#endif

int main(void)
{
#ifdef IOQ3_BOARD_SMOKE
    board_smoke_run();
    return 0;
#else
    for (;;) {
        __WFI();
    }
#endif
}
