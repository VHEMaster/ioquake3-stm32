#include <string.h>

#include "board_startup.h"
#include "stm32h747i_discovery_sd.h"
#include "stm32h747i_discovery_sdram.h"
#include "loose_files.h"
#include "map_probe.h"
#include "ff_gen_drv.h"

#define SD_INSTANCE 0U
#define SD_SECTOR_BYTES 512U
#define SD_CHUNK_SECTORS 4U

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

static DSTATUS sd_status = STA_NOINIT;
static uint32_t sd_sector_count;
static uint32_t sd_buffer[SD_CHUNK_SECTORS * SD_SECTOR_BYTES / sizeof(uint32_t)];
static FATFS sd_volume;

static DSTATUS board_sd_initialize(BYTE lun)
{
    BSP_SD_CardInfo info;

    sd_status = STA_NOINIT;
    board_smoke_sd.driver_status = BSP_SD_Init(lun);
    if (board_smoke_sd.driver_status != BSP_ERROR_NONE) {
        if (BSP_SD_IsDetected(lun) != SD_PRESENT) {
            sd_status |= STA_NODISK;
        }
        return sd_status;
    }

    board_smoke_sd.driver_status = BSP_SD_GetCardInfo(lun, &info);
    if (board_smoke_sd.driver_status != BSP_ERROR_NONE) {
        return sd_status;
    }
    if (info.LogBlockSize != SD_SECTOR_BYTES || info.LogBlockNbr == 0U) {
        board_smoke_sd.driver_status = BSP_ERROR_COMPONENT_FAILURE;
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
    return sd_status | STA_PROTECT;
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
        board_smoke_sd.driver_status = BSP_SD_ReadBlocks(lun, sd_buffer, sector, chunk);
        if (board_smoke_sd.driver_status != BSP_ERROR_NONE) {
            return RES_ERROR;
        }
        memcpy(data, sd_buffer, chunk * SD_SECTOR_BYTES);
        data += chunk * SD_SECTOR_BYTES;
        sector += chunk;
        count -= chunk;
    }
    return RES_OK;
}

static DRESULT board_sd_write(BYTE lun, const BYTE *data, LBA_t sector, UINT count)
{
    (void)lun;
    (void)data;
    (void)sector;
    (void)count;
    return RES_WRPRT;
}

static DRESULT board_sd_ioctl(BYTE lun, BYTE command, void *data)
{
    (void)data;
    if ((board_sd_status(lun) & STA_NOINIT) != 0U) {
        return RES_NOTRDY;
    }
    return command == CTRL_SYNC ? RES_OK : RES_PARERR;
}

static const Diskio_drvTypeDef sd_driver = {
    .disk_initialize = board_sd_initialize,
    .disk_status = board_sd_status,
    .disk_read = board_sd_read,
    .disk_write = board_sd_write,
    .disk_ioctl = board_sd_ioctl
};

void board_storage_probe(void)
{
    RCC_PeriphCLKInitTypeDef clock = {
        .PeriphClockSelection = RCC_PERIPHCLK_SDMMC,
        .SdmmcClockSelection = RCC_SDMMCCLKSOURCE_PLL
    };
    char drive[4];
    FIL file;

    board_smoke_sd.stage = SD_PROBE_CLOCK;
    board_smoke_sd.file_status = FR_NOT_READY;
    board_smoke_sd.driver_status = HAL_RCCEx_PeriphCLKConfig(&clock);
    if (board_smoke_sd.driver_status != HAL_OK) {
        return;
    }

    board_smoke_sd.stage = SD_PROBE_LINK;
    if (FATFS_LinkDriver(&sd_driver, drive) != 0U) {
        board_smoke_sd.file_status = FR_INVALID_DRIVE;
        return;
    }

    board_smoke_sd.stage = SD_PROBE_MOUNT;
    const FRESULT mount_status = f_mount(&sd_volume, drive, 1U);
    FRESULT status = mount_status;
    if (status == FR_OK) {
        board_smoke_sd.stage = SD_PROBE_OPEN;
        status = ioq3_fatfs_open(drive[0], "default.cfg", &file);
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
    }

    board_smoke_sd.file_status = status;
    if (status == FR_OK) {
        board_smoke_sd.stage = SD_PROBE_DONE;
    }
    if (mount_status == FR_OK) {
        ioq3_map_probe(drive[0], (void *)SDRAM_DEVICE_ADDR, SDRAM_DEVICE_SIZE, &board_smoke_map);
    }
    f_mount(NULL, drive, 0U);
    FATFS_UnLinkDriver(drive);
}

void SDMMC1_IRQHandler(void)
{
    BSP_SD_IRQHandler(SD_INSTANCE);
}
