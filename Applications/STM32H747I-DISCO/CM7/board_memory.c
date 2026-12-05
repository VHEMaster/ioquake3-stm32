#include "board_startup.h"
#include "stm32h747i_discovery_qspi.h"
#include "stm32h747i_discovery_sdram.h"

#ifdef IOQ3_BOARD_SMOKE
#include "board_smoke.h"

#define QSPI_CHECK_SIZE 32U
#define MICRON_MANUFACTURER_ID 0x20U

volatile uint8_t board_smoke_qspi_id[4];
volatile struct {
    uintptr_t address;
    uint32_t expected;
    uint32_t actual;
} board_smoke_memory_failure;
#endif

enum board_memory_cache_policy {
    BOARD_MEMORY_NON_CACHEABLE,
    BOARD_MEMORY_WRITE_THROUGH,
    BOARD_MEMORY_WRITE_BACK
};

/* Higher MPU region numbers override the enclosing region. */
#define SDRAM_MPU_REGION MPU_REGION_NUMBER0
#define QSPI_MPU_REGION MPU_REGION_NUMBER1
#define FRAMEBUFFER_MPU_REGION MPU_REGION_NUMBER2
#define QSPI_XIP_MPU_REGION MPU_REGION_NUMBER3

#ifdef IOQ3_STM32_GAME
extern unsigned char __touch_overlay_start[];
#define TOUCH_MPU_REGION MPU_REGION_NUMBER5
#endif

static void board_memory_region(uint8_t region, uint32_t address, uint8_t size,
                                uint8_t access, uint8_t disable_execute,
                                enum board_memory_cache_policy policy)
{
    MPU_Region_InitTypeDef config = {
        .Enable = MPU_REGION_ENABLE,
        .Number = region,
        .BaseAddress = address,
        .Size = size,
        .TypeExtField = policy == BOARD_MEMORY_WRITE_THROUGH ? MPU_TEX_LEVEL0 : MPU_TEX_LEVEL1,
        .AccessPermission = access,
        .DisableExec = disable_execute,
        .IsShareable = policy == BOARD_MEMORY_NON_CACHEABLE ?
                       MPU_ACCESS_SHAREABLE : MPU_ACCESS_NOT_SHAREABLE,
        .IsCacheable = policy == BOARD_MEMORY_NON_CACHEABLE ?
                       MPU_ACCESS_NOT_CACHEABLE : MPU_ACCESS_CACHEABLE,
        .IsBufferable = policy == BOARD_MEMORY_WRITE_BACK ?
                        MPU_ACCESS_BUFFERABLE : MPU_ACCESS_NOT_BUFFERABLE
    };

    __DSB();
    HAL_MPU_ConfigRegion(&config);
    __DSB();
    __ISB();
}

#ifdef IOQ3_BOARD_SMOKE
static int32_t board_memory_mismatch(uintptr_t address, uint32_t expected,
                                     uint32_t actual)
{
    board_smoke_memory_failure.address = address;
    board_smoke_memory_failure.expected = expected;
    board_smoke_memory_failure.actual = actual;
    return BSP_ERROR_COMPONENT_FAILURE;
}

static int32_t board_sdram_check(uint32_t pattern)
{
    volatile uint32_t *const sdram = (volatile uint32_t *)SDRAM_DEVICE_ADDR;
    const uint32_t last = SDRAM_DEVICE_SIZE / sizeof(*sdram) - 1U;

    sdram[0] = pattern;
    for (uint32_t index = 1U; index < last; index <<= 1U) {
        sdram[index] = pattern ^ index;
    }
    sdram[last] = pattern ^ last;

    __DSB();
    HAL_Delay(70U);

    uint32_t actual = sdram[0];
    if (actual != pattern) {
        return board_memory_mismatch((uintptr_t)&sdram[0], pattern, actual);
    }
    for (uint32_t index = 1U; index < last; index <<= 1U) {
        actual = sdram[index];
        if (actual != (pattern ^ index)) {
            return board_memory_mismatch((uintptr_t)&sdram[index], pattern ^ index, actual);
        }
    }
    actual = sdram[last];
    if (actual != (pattern ^ last)) {
        return board_memory_mismatch((uintptr_t)&sdram[last], pattern ^ last, actual);
    }

    return BSP_ERROR_NONE;
}

#endif

static int32_t board_qspi_init(void)
{
#ifdef IOQ3_BOARD_SMOKE
    /* ES0445: leave one block at the mapped boundary to avoid the last-byte erratum. */
    static const uint32_t offsets[] = {0U, MT25TL01G_FLASH_SIZE - 2U * QSPI_CHECK_SIZE};
    uint8_t reference[sizeof(offsets) / sizeof(offsets[0])][QSPI_CHECK_SIZE];
    uint8_t id[sizeof(board_smoke_qspi_id)] = {0};
#endif
    BSP_QSPI_Init_t config = {
        .InterfaceMode = BSP_QSPI_SPI_4IO_MODE,
        .TransferRate = BSP_QSPI_STR_TRANSFER,
        .DualFlashMode = MT25TL01G_DUALFLASH_ENABLE
    };

#ifdef IOQ3_BOARD_SMOKE
    board_smoke_stage = BOARD_SMOKE_QSPI_INIT;
#endif
    int32_t status = BSP_QSPI_Init(0U, &config);
    if (status != BSP_ERROR_NONE) {
        return status;
    }

#ifdef IOQ3_BOARD_SMOKE
    board_smoke_stage = BOARD_SMOKE_QSPI_READ;
    status = BSP_QSPI_ReadID(0U, id);
    if (status != BSP_ERROR_NONE) {
        return status;
    }
    for (uint32_t i = 0; i < sizeof(id); i++) {
        board_smoke_qspi_id[i] = id[i];
    }
    if (id[0] != MICRON_MANUFACTURER_ID) {
        return BSP_ERROR_COMPONENT_FAILURE;
    }

    for (uint32_t sample = 0; sample < sizeof(offsets) / sizeof(offsets[0]); sample++) {
        status = BSP_QSPI_Read(0U, reference[sample], offsets[sample], QSPI_CHECK_SIZE);
        if (status != BSP_ERROR_NONE) {
            return status;
        }
    }

    board_smoke_stage = BOARD_SMOKE_QSPI_MAP;
#endif
    status = BSP_QSPI_EnableMemoryMappedMode(0U);
    if (status != BSP_ERROR_NONE) {
        return status;
    }
    board_memory_region(QSPI_MPU_REGION, QSPI_BASE_ADDRESS, MPU_REGION_SIZE_128MB,
                        MPU_REGION_PRIV_RO_URO, MPU_INSTRUCTION_ACCESS_DISABLE,
                        BOARD_MEMORY_WRITE_THROUGH);
#ifdef IOQ3_STM32_GAME_XIP
    board_memory_region(QSPI_XIP_MPU_REGION, QSPI_BASE_ADDRESS, MPU_REGION_SIZE_8MB,
                        MPU_REGION_PRIV_RO_URO, MPU_INSTRUCTION_ACCESS_ENABLE,
                        BOARD_MEMORY_WRITE_THROUGH);
#endif

#ifdef IOQ3_BOARD_SMOKE
    board_smoke_stage = BOARD_SMOKE_QSPI_CHECK;
    for (uint32_t sample = 0; sample < sizeof(offsets) / sizeof(offsets[0]); sample++) {
        volatile const uint8_t *mapped =
            (volatile const uint8_t *)(QSPI_BASE_ADDRESS + offsets[sample]);
        for (uint32_t i = 0; i < QSPI_CHECK_SIZE; i++) {
            uint8_t actual = mapped[i];
            if (actual != reference[sample][i]) {
                return board_memory_mismatch((uintptr_t)&mapped[i], reference[sample][i], actual);
            }
        }
    }

#endif
    return BSP_ERROR_NONE;
}

int32_t board_memory_init(void)
{
    RCC_PeriphCLKInitTypeDef clocks = {
        .PeriphClockSelection = RCC_PERIPHCLK_FMC | RCC_PERIPHCLK_QSPI | RCC_PERIPHCLK_CKPER,
        .FmcClockSelection = RCC_FMCCLKSOURCE_D1HCLK,
        .QspiClockSelection = RCC_QSPICLKSOURCE_CLKP,
        .CkperClockSelection = RCC_CLKPSOURCE_HSI
    };

    HAL_MPU_Disable();
#ifdef IOQ3_STM32_GAME
    board_memory_region(TOUCH_MPU_REGION, (uint32_t)(uintptr_t)__touch_overlay_start,
                        MPU_REGION_SIZE_512KB, MPU_REGION_FULL_ACCESS,
                        MPU_INSTRUCTION_ACCESS_DISABLE, BOARD_MEMORY_NON_CACHEABLE);
#endif
    board_memory_region(SDRAM_MPU_REGION, SDRAM_DEVICE_ADDR, MPU_REGION_SIZE_32MB,
                        MPU_REGION_NO_ACCESS, MPU_INSTRUCTION_ACCESS_DISABLE,
                        BOARD_MEMORY_NON_CACHEABLE);
    board_memory_region(QSPI_MPU_REGION, QSPI_BASE_ADDRESS, MPU_REGION_SIZE_128MB,
                        MPU_REGION_NO_ACCESS, MPU_INSTRUCTION_ACCESS_DISABLE,
                        BOARD_MEMORY_NON_CACHEABLE);
#ifdef IOQ3_STM32_GAME
    /* Match ETH_DMA_RAM in Game.cmake. The Ethernet DMA cannot access DTCM. */
    board_memory_region(MPU_REGION_NUMBER4, 0x30000000U, MPU_REGION_SIZE_32KB,
                        MPU_REGION_FULL_ACCESS, MPU_INSTRUCTION_ACCESS_DISABLE,
                        BOARD_MEMORY_NON_CACHEABLE);
#endif
    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);

#ifdef IOQ3_BOARD_SMOKE
    board_smoke_stage = BOARD_SMOKE_MEMORY_CLOCK;
#endif
    HAL_StatusTypeDef clock_status = HAL_RCCEx_PeriphCLKConfig(&clocks);
    if (clock_status != HAL_OK) {
        return clock_status;
    }

#ifdef IOQ3_BOARD_SMOKE
    board_smoke_stage = BOARD_SMOKE_SDRAM_INIT;
#endif
    int32_t status = BSP_SDRAM_Init(0U);
    if (status != BSP_ERROR_NONE) {
        return status;
    }
    // LTDC and DMA2D share the framebuffer with the CPU.
    board_memory_region(FRAMEBUFFER_MPU_REGION, SDRAM_DEVICE_ADDR, BOARD_FRAMEBUFFER_MPU_SIZE,
                        MPU_REGION_FULL_ACCESS, MPU_INSTRUCTION_ACCESS_DISABLE,
                        BOARD_MEMORY_NON_CACHEABLE);
    board_memory_region(SDRAM_MPU_REGION, SDRAM_DEVICE_ADDR, MPU_REGION_SIZE_32MB,
                        MPU_REGION_FULL_ACCESS, MPU_INSTRUCTION_ACCESS_DISABLE,
                        BOARD_MEMORY_WRITE_BACK);

#ifdef IOQ3_BOARD_SMOKE
    board_smoke_stage = BOARD_SMOKE_SDRAM_CHECK;
    status = board_sdram_check(0xA5A5A5A5U);
    if (status == BSP_ERROR_NONE) {
        status = board_sdram_check(0x5A5A5A5AU);
    }
    if (status != BSP_ERROR_NONE) {
        return status;
    }

#endif
    return board_qspi_init();
}

void MDMA_IRQHandler(void)
{
    BSP_SDRAM_IRQHandler(0U);
}

void QUADSPI_IRQHandler(void)
{
    HAL_QSPI_IRQHandler(&hqspi);
}
