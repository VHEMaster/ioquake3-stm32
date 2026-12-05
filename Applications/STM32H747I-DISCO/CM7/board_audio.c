#include "board_audio_config.h"
#include "board_touch.h"

#if IOQ3_STM32_AUDIO_ENABLED
#include "client/snd_local.h"
#include "board_platform.h"
#include "board_startup.h"
#include "stm32h747i_discovery_bus.h"
#include "wm8994.h"

#define AUDIO_CODEC_ADDRESS 0x34U
#define AUDIO_CODEC_VOLUME 32U
#define AUDIO_CHANNELS 2U
#define AUDIO_DMA_SAMPLES (BOARD_AUDIO_FRAMES * AUDIO_CHANNELS)
#define AUDIO_DMA_BYTES (AUDIO_DMA_SAMPLES * sizeof(int16_t))

_Static_assert(AUDIO_DMA_SAMPLES <= UINT16_MAX, "SAI DMA transfer count exceeds NDTR");

static SAI_HandleTypeDef sai;
static DMA_HandleTypeDef output_dma;
static WM8994_Object_t codec;
static volatile uint32_t audio_wraps;

volatile uint32_t board_audio_dma_errors;
volatile uint32_t board_audio_underruns;

static HAL_StatusTypeDef audio_transport_init(void)
{
    // HSE / 5 * (78 + 5269 / 8192) / 8 gives the 49.152 MHz SAI kernel clock.
    RCC_PeriphCLKInitTypeDef clocks = {
        .PeriphClockSelection = RCC_PERIPHCLK_SAI1,
        .Sai1ClockSelection = RCC_SAI1CLKSOURCE_PLL2,
        .PLL2 = {
            .PLL2M = 5U,
            .PLL2N = 78U,
            .PLL2P = 8U,
            .PLL2Q = 2U,
            .PLL2R = 2U,
            .PLL2RGE = RCC_PLL2VCIRANGE_2,
            .PLL2VCOSEL = RCC_PLL2VCOWIDE,
            .PLL2FRACN = 5269U
        }
    };
    if (HAL_RCCEx_PeriphCLKConfig(&clocks) != HAL_OK) {
        return HAL_ERROR;
    }

    __HAL_RCC_SAI1_CLK_ENABLE();
    __HAL_RCC_DMA2_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();

    GPIO_InitTypeDef pins = {
        .Pin = GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6,
        .Mode = GPIO_MODE_AF_PP,
        .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_VERY_HIGH,
        .Alternate = GPIO_AF6_SAI1
    };
    HAL_GPIO_Init(GPIOE, &pins);
    pins.Pin = GPIO_PIN_7;
    HAL_GPIO_Init(GPIOG, &pins);

    output_dma.Instance = DMA2_Stream1;
    output_dma.Init = (DMA_InitTypeDef){
        .Request = DMA_REQUEST_SAI1_A,
        .Direction = DMA_MEMORY_TO_PERIPH,
        .PeriphInc = DMA_PINC_DISABLE,
        .MemInc = DMA_MINC_ENABLE,
        .PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD,
        .MemDataAlignment = DMA_MDATAALIGN_HALFWORD,
        .Mode = DMA_CIRCULAR,
        .Priority = DMA_PRIORITY_HIGH,
        .FIFOMode = DMA_FIFOMODE_ENABLE,
        .FIFOThreshold = DMA_FIFO_THRESHOLD_FULL,
        .MemBurst = DMA_MBURST_SINGLE,
        .PeriphBurst = DMA_PBURST_SINGLE
    };

    if (HAL_DMA_Init(&output_dma) != HAL_OK) {
        return HAL_ERROR;
    }

    sai.Instance = SAI1_Block_A;
    sai.Init = (SAI_InitTypeDef){
        .AudioMode = SAI_MODEMASTER_TX,
        .Synchro = SAI_ASYNCHRONOUS,
        .OutputDrive = SAI_OUTPUTDRIVE_ENABLE,
        .NoDivider = SAI_MASTERDIVIDER_ENABLE,
        .FIFOThreshold = SAI_FIFOTHRESHOLD_1QF,
        .AudioFrequency = SAI_AUDIO_FREQUENCY_16K,
        .SynchroExt = SAI_SYNCEXT_DISABLE,
        .MonoStereoMode = SAI_STEREOMODE,
        .CompandingMode = SAI_NOCOMPANDING,
        .TriState = SAI_OUTPUT_NOTRELEASED,
        .Protocol = SAI_FREE_PROTOCOL,
        .DataSize = SAI_DATASIZE_16,
        .FirstBit = SAI_FIRSTBIT_MSB,
        .ClockStrobing = SAI_CLOCKSTROBING_RISINGEDGE,
        .MckOverSampling = SAI_MCK_OVERSAMPLING_DISABLE,
        .MckOutput = SAI_MCK_OUTPUT_ENABLE
    };
    sai.FrameInit = (SAI_FrameInitTypeDef){
        .FrameLength = 128U,
        .ActiveFrameLength = 64U,
        .FSDefinition = SAI_FS_CHANNEL_IDENTIFICATION,
        .FSPolarity = SAI_FS_ACTIVE_LOW,
        .FSOffset = SAI_FS_BEFOREFIRSTBIT
    };
    sai.SlotInit = (SAI_SlotInitTypeDef){
        .SlotSize = SAI_SLOTSIZE_DATASIZE,
        .SlotNumber = 4U,
        .SlotActive = SAI_SLOTACTIVE_0 | SAI_SLOTACTIVE_2
    };
    __HAL_LINKDMA(&sai, hdmatx, output_dma);
    if (HAL_SAI_Init(&sai) != HAL_OK) {
        return HAL_ERROR;
    }

    // Provide MCLK to the codec while it starts up.
    __HAL_SAI_ENABLE(&sai);
    HAL_NVIC_SetPriority(DMA2_Stream1_IRQn, 14U, 0U);
    HAL_NVIC_EnableIRQ(DMA2_Stream1_IRQn);
    HAL_NVIC_SetPriority(SAI1_IRQn, 14U, 0U);
    HAL_NVIC_EnableIRQ(SAI1_IRQn);
    return HAL_OK;
}

static int32_t audio_codec_init(void)
{
    WM8994_IO_t bus = {
        .Address = AUDIO_CODEC_ADDRESS,
        .Init = BSP_I2C4_Init,
        .DeInit = BSP_I2C4_DeInit,
        .ReadReg = BSP_I2C4_ReadReg16,
        .WriteReg = BSP_I2C4_WriteReg16,
        .GetTick = BSP_GetTick
    };
    WM8994_Init_t config = {
        .Frequency = WM8994_FREQUENCY_16K,
        .Resolution = WM8994_RESOLUTION_16b,
        .InputDevice = WM8994_IN_NONE,
        .OutputDevice = WM8994_OUT_HEADPHONE,
        .Volume = AUDIO_CODEC_VOLUME
    };
    uint32_t id;
    codec = (WM8994_Object_t){0};
    if (WM8994_RegisterBusIO(&codec, &bus) != WM8994_OK ||
        WM8994_Reset(&codec) != WM8994_OK ||
        WM8994_ReadID(&codec, &id) != WM8994_OK || id != WM8994_ID) {
        return WM8994_ERROR;
    }
    return WM8994_Init(&codec, &config);
}

static void audio_transport_stop(void)
{
    HAL_NVIC_DisableIRQ(DMA2_Stream1_IRQn);
    HAL_NVIC_DisableIRQ(SAI1_IRQn);
    if (sai.Instance) {
        HAL_SAI_DMAStop(&sai);
        HAL_SAI_DeInit(&sai);
    }
    if (output_dma.Instance) {
        HAL_DMA_DeInit(&output_dma);
    }
    HAL_NVIC_ClearPendingIRQ(DMA2_Stream1_IRQn);
    HAL_NVIC_ClearPendingIRQ(SAI1_IRQn);
    __HAL_RCC_SAI1_CLK_DISABLE();
    sai = (SAI_HandleTypeDef){0};
    output_dma = (DMA_HandleTypeDef){0};
}

qboolean SNDDMA_Init(void)
{
    const size_t lcd_bytes = board_framebuffer.pitch_bytes * board_framebuffer.height;
    const size_t offset = (lcd_bytes + 31U) & ~(size_t)31U;
    const size_t limit = BOARD_FRAMEBUFFER_RESERVATION - BOARD_TOUCH_OVERLAY_BYTES;
    if (offset > limit || AUDIO_DMA_BYTES > limit - offset) {
        Com_Printf("Audio DMA buffer does not fit after the LCD framebuffer.\n");
        return qfalse;
    }

    byte *const buffer = (byte *)board_framebuffer.pixels + offset;
    Com_Memset(buffer, 0, AUDIO_DMA_BYTES);
    __DSB();

    audio_wraps = 0U;
    board_audio_dma_errors = 0U;
    board_audio_underruns = 0U;
    if (audio_transport_init() != HAL_OK) {
        Com_Printf("Could not initialize SAI1 and DMA2.\n");
        audio_transport_stop();
        return qfalse;
    }
    if (!board_touch_suspend_bus()) {
        Com_Printf("Could not acquire I2C4 for the WM8994 headphone output.\n");
        audio_transport_stop();
        return qfalse;
    }
    if (audio_codec_init() != WM8994_OK) {
        board_touch_resume_bus();
        Com_Printf("Could not initialize the WM8994 headphone output.\n");
        audio_transport_stop();
        return qfalse;
    }

    const bool playing = HAL_SAI_Transmit_DMA(&sai, buffer, AUDIO_DMA_SAMPLES) == HAL_OK &&
                         WM8994_Play(&codec) == WM8994_OK;
    board_touch_resume_bus();
    if (!playing) {
        Com_Printf("Could not start headphone playback.\n");
        SNDDMA_Shutdown();
        return qfalse;
    }
    __HAL_DMA_DISABLE_IT(&output_dma, DMA_IT_HT);

    dma = (dma_t){
        .channels = AUDIO_CHANNELS,
        .samples = AUDIO_DMA_SAMPLES,
        .fullsamples = BOARD_AUDIO_FRAMES,
        .submission_chunk = BOARD_AUDIO_MIX_GUARD,
        .samplebits = 16,
        .speed = BOARD_AUDIO_RATE,
        .buffer = buffer
    };
    return qtrue;
}

static unsigned int audio_position(unsigned int *wraps)
{
    // NDTR can reload before the completion IRQ increments the lap count.
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    *wraps = audio_wraps;
    uint32_t remaining = __HAL_DMA_GET_COUNTER(&output_dma);
    if (__HAL_DMA_GET_FLAG(&output_dma, __HAL_DMA_GET_TC_FLAG_INDEX(&output_dma))) {
        ++*wraps;
        remaining = __HAL_DMA_GET_COUNTER(&output_dma);
    }
    __set_PRIMASK(primask);
    return remaining == 0U ? 0U : AUDIO_DMA_SAMPLES - remaining;
}

int SNDDMA_GetDMAPos(void)
{
    unsigned int wraps;
    return dma.buffer ? (int)audio_position(&wraps) : 0;
}

unsigned int SNDDMA_GetPlayedFrames(void)
{
    unsigned int wraps;
    if (!dma.buffer) {
        return 0U;
    }
    const unsigned int position = audio_position(&wraps);
    return wraps * BOARD_AUDIO_FRAMES + position / AUDIO_CHANNELS;
}

void SNDDMA_Shutdown(void)
{
    if (board_touch_suspend_bus()) {
        WM8994_Stop(&codec, WM8994_PDWN_HW);
        board_touch_resume_bus();
    }
    audio_transport_stop();
    Com_Memset(&dma, 0, sizeof(dma));
}

void SNDDMA_BeginPainting(void) {}

void SNDDMA_Submit(void)
{
    // The PCM ring shares the LCD's non-cacheable SDRAM reservation.
    __DSB();
}

void DMA2_Stream1_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&output_dma);
}

void SAI1_IRQHandler(void)
{
    HAL_SAI_IRQHandler(&sai);
}

void HAL_SAI_TxCpltCallback(SAI_HandleTypeDef *instance)
{
    if (instance == &sai) {
        ++audio_wraps;
    }
}

void HAL_SAI_ErrorCallback(SAI_HandleTypeDef *instance)
{
    if (instance == &sai) {
        ++board_audio_dma_errors;
    }
}

#endif
