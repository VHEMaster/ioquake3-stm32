#include "stm32h7xx.h"
#include "board_smoke.h"

int main(void)
{
    SCB_EnableICache();
    board_smoke_run();
    return 0;
}
