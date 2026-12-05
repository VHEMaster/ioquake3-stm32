#include <string.h>

#include "board_startup.h"
#include "stm32h747i_discovery_sd.h"
#include "ff_gen_drv.h"
#ifdef IOQ3_BOARD_SMOKE
#include "stm32h747i_discovery_sdram.h"
#include "loose_files.h"
#include "map_probe.h"
#else
#include "board_platform.h"
#endif

#define SD_INSTANCE 0U
#define SD_SECTOR_BYTES 512U
#define SD_CHUNK_SECTORS 4U

#ifdef IOQ3_BOARD_SMOKE
enum {
    SD_PROBE_CLOCK = 1,
    SD_PROBE_LINK,
    SD_PROBE_MOUNT,
    SD_PROBE_OPEN,
    SD_PROBE_READ,
    SD_PROBE_DONE
};

volatile struct {
    uint32_t stage;
    int32_t driver_status;
    FRESULT file_status;
    UINT bytes_read;
    BYTE data[64];
} board_smoke_sd;

ioq3_map_probe_result_t board_smoke_map;
#endif

static DSTATUS sd_status = STA_NOINIT;
static uint32_t sd_sector_count;
static uint32_t sd_buffer[SD_CHUNK_SECTORS * SD_SECTOR_BYTES / sizeof(uint32_t)];
static FATFS sd_volume;
static char sd_drive[4];
static int32_t sd_driver_status;
static uint8_t sd_mounted;

static DSTATUS board_sd_initialize(BYTE lun)
{
    BSP_SD_CardInfo info;

    sd_status = STA_NOINIT;
    sd_driver_status = BSP_SD_Init(lun);
    if (sd_driver_status != BSP_ERROR_NONE) {
        if (BSP_SD_IsDetected(lun) != SD_PRESENT) {
            sd_status |= STA_NODISK;
        }
        return sd_status;
    }

    sd_driver_status = BSP_SD_GetCardInfo(lun, &info);
    if (sd_driver_status != BSP_ERROR_NONE) {
        return sd_status;
    }
    if (info.LogBlockSize != SD_SECTOR_BYTES || info.LogBlockNbr == 0U) {
        sd_driver_status = BSP_ERROR_COMPONENT_FAILURE;
        return sd_status;
    }

    sd_sector_count = info.LogBlockNbr;
    sd_status = 0;
    return sd_status;
}

static DSTATUS board_sd_status(BYTE lun)
{
    if ((sd_status & STA_NOINIT) == 0U && BSP_SD_IsDetected(lun) != SD_PRESENT) {
        sd_status = STA_NOINIT | STA_NODISK;
    }
#ifdef IOQ3_BOARD_SMOKE
    return sd_status | STA_PROTECT;
#else
    return sd_status;
#endif
}

static DRESULT board_sd_read(BYTE lun, BYTE *data, LBA_t sector, UINT count)
{
    if ((board_sd_status(lun) & STA_NOINIT) != 0U) {
        return RES_NOTRDY;
    }
    if (!data || count == 0U || sector >= sd_sector_count || count > sd_sector_count - sector) {
        return RES_PARERR;
    }

    while (count != 0U) {
        UINT chunk = count < SD_CHUNK_SECTORS ? count : SD_CHUNK_SECTORS;
        sd_driver_status = BSP_SD_ReadBlocks(lun, sd_buffer, sector, chunk);
        if (sd_driver_status != BSP_ERROR_NONE) {
            return RES_ERROR;
        }
        memcpy(data, sd_buffer, chunk * SD_SECTOR_BYTES);
        data += chunk * SD_SECTOR_BYTES;
        sector += chunk;
        count -= chunk;
    }
    return RES_OK;
}

#ifndef IOQ3_BOARD_SMOKE
static DRESULT board_sd_wait_ready(BYTE lun)
{
    const uint32_t start = HAL_GetTick();

    do {
        if ((board_sd_status(lun) & STA_NOINIT) != 0U) {
            return RES_NOTRDY;
        }
        if (BSP_SD_GetCardState(lun) == SD_TRANSFER_OK) {
            return RES_OK;
        }
    } while ((uint32_t)(HAL_GetTick() - start) < 1000U);

    return RES_ERROR;
}
#endif

static DRESULT board_sd_write(BYTE lun, const BYTE *data, LBA_t sector, UINT count)
{
#ifdef IOQ3_BOARD_SMOKE
    (void)lun;
    (void)data;
    (void)sector;
    (void)count;
    return RES_WRPRT;
#else
    if ((board_sd_status(lun) & STA_NOINIT) != 0U) {
        return RES_NOTRDY;
    }
    if (!data || count == 0U || sector >= sd_sector_count || count > sd_sector_count - sector) {
        return RES_PARERR;
    }

    while (count != 0U) {
        UINT chunk = count < SD_CHUNK_SECTORS ? count : SD_CHUNK_SECTORS;
        memcpy(sd_buffer, data, chunk * SD_SECTOR_BYTES);
        sd_driver_status = BSP_SD_WriteBlocks(lun, sd_buffer, sector, chunk);
        if (sd_driver_status != BSP_ERROR_NONE) {
            return RES_ERROR;
        }
        DRESULT status = board_sd_wait_ready(lun);
        if (status != RES_OK) {
            return status;
        }
        data += chunk * SD_SECTOR_BYTES;
        sector += chunk;
        count -= chunk;
    }
    return RES_OK;
#endif
}

static DRESULT board_sd_ioctl(BYTE lun, BYTE command, void *data)
{
    if ((board_sd_status(lun) & STA_NOINIT) != 0U) {
        return RES_NOTRDY;
    }
#ifdef IOQ3_BOARD_SMOKE
    (void)data;
    return command == CTRL_SYNC ? RES_OK : RES_PARERR;
#else
    switch (command) {
    case CTRL_SYNC:
        return board_sd_wait_ready(lun);
    case GET_SECTOR_COUNT:
        *(LBA_t *)data = sd_sector_count;
        return RES_OK;
    case GET_SECTOR_SIZE:
        *(WORD *)data = SD_SECTOR_BYTES;
        return RES_OK;
    case GET_BLOCK_SIZE:
        *(DWORD *)data = 1U;
        return RES_OK;
    default:
        return RES_PARERR;
    }
#endif
}

static const Diskio_drvTypeDef sd_driver = {
    .disk_initialize = board_sd_initialize,
    .disk_status = board_sd_status,
    .disk_read = board_sd_read,
    .disk_write = board_sd_write,
    .disk_ioctl = board_sd_ioctl
};

static void board_storage_unmount(void)
{
    f_mount(NULL, sd_drive, 0U);
    FATFS_UnLinkDriver(sd_drive);
    sd_mounted = 0U;
}

#ifdef IOQ3_BOARD_SMOKE
static
#endif
FRESULT board_storage_mount(void)
{
    if (sd_mounted != 0U) {
        return FR_OK;
    }

    RCC_PeriphCLKInitTypeDef clock = {
        .PeriphClockSelection = RCC_PERIPHCLK_SDMMC,
        .SdmmcClockSelection = RCC_SDMMCCLKSOURCE_PLL
    };
#ifdef IOQ3_BOARD_SMOKE
    board_smoke_sd.stage = SD_PROBE_CLOCK;
#endif
    sd_driver_status = HAL_RCCEx_PeriphCLKConfig(&clock);
    if (sd_driver_status != HAL_OK) {
        return FR_NOT_READY;
    }

#ifdef IOQ3_BOARD_SMOKE
    board_smoke_sd.stage = SD_PROBE_LINK;
#endif
    if (FATFS_LinkDriver(&sd_driver, sd_drive) != 0U) {
        return FR_INVALID_DRIVE;
    }

#ifdef IOQ3_BOARD_SMOKE
    board_smoke_sd.stage = SD_PROBE_MOUNT;
#endif
    FRESULT result = f_mount(&sd_volume, sd_drive, 1U);
    if (result == FR_OK) {
        sd_mounted = 1U;
    } else {
        board_storage_unmount();
    }
    return result;
}

#ifdef IOQ3_BOARD_SMOKE
void board_storage_probe(void)
{
    FIL file;
    FRESULT status = board_storage_mount();
    if (status != FR_OK) {
        board_smoke_sd.driver_status = sd_driver_status;
        board_smoke_sd.file_status = status;
        return;
    }

    board_smoke_sd.stage = SD_PROBE_OPEN;
    status = ioq3_fatfs_open(sd_drive[0], "default.cfg", &file);
    if (status == FR_OK) {
        BYTE data[sizeof(board_smoke_sd.data)];
        UINT bytes_read = 0U;

        board_smoke_sd.stage = SD_PROBE_READ;
        status = f_read(&file, data, sizeof(data), &bytes_read);
        FRESULT close_status = f_close(&file);
        if (status == FR_OK) {
            status = close_status;
        }
        for (UINT i = 0; i < bytes_read; i++) {
            board_smoke_sd.data[i] = data[i];
        }
        board_smoke_sd.bytes_read = bytes_read;
    }

    board_smoke_sd.file_status = status;
    if (status == FR_OK) {
        board_smoke_sd.stage = SD_PROBE_DONE;
    }
    ioq3_map_probe(sd_drive[0], (void *)SDRAM_DEVICE_ADDR, SDRAM_DEVICE_SIZE, &board_smoke_map);
    board_smoke_sd.driver_status = sd_driver_status;
    board_storage_unmount();
}
#else
const char *board_storage_volume(void)
{
    return sd_mounted != 0U ? sd_drive : NULL;
}
#endif

void SDMMC1_IRQHandler(void)
{
    BSP_SD_IRQHandler(SD_INSTANCE);
}
