/* ###### Includes ###### */
#include "sd_drv.h"
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include <string.h>
#include <sys/stat.h>
#include <sys/unistd.h>

/* ###### Private types ###### */

/**
 * @brief Singleton state: the SD card mount and SPI bus (card
 * initialization only, not file storage).
 */
typedef struct
{
    sdmmc_card_t* card;        ///< SD card object returned by ESP-IDF
    sdmmc_host_t  host;        ///< SPI host configuration
    base_log_t    log;         ///< Logging handle for driver messages
    bool          initialized; ///< Initialization state flag

} sd_drv_t;

/* ###### Private functions ###### */

/* ###### Private variables ###### */
static sd_drv_t s_dev = {0};

/* ###### Public function implementation ###### */
int sd_drv_open(const sd_drv_config_t* cfg)
{
    if (cfg == NULL)
    {
        return SD_DRV_ERROR;
    }

    /* Initialize only once */
    if (s_dev.initialized == true)
    {
        BASE_LOG(cfg->log, BASE_LOG_WARN, "SD card already initialized");
        return SD_DRV_OK;
    }

    s_dev.log = cfg->log;

    /* Configure SPI bus */
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.max_freq_khz =
        1000; // Will be used after init. With the POC hardware setup more than
              // 1 MHz fails, probably because of long wires etc.
    // NOTE: Can be changed with production ready PCB.

    spi_bus_config_t bus_cfg = {
        .mosi_io_num     = cfg->mosi_pin,
        .miso_io_num     = cfg->miso_pin,
        .sclk_io_num     = cfg->clk_pin,
        .quadwp_io_num   = -1,
        .quadhd_io_num   = -1,
        .max_transfer_sz = 4096,
    };

    esp_err_t ret = spi_bus_initialize((spi_host_device_t)host.slot, &bus_cfg,
                                       SPI_DMA_CH_AUTO);

    if (ret != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR, "Failed to initialize SPI bus");
        return SD_DRV_ERROR;
    }

    /* Configure SD card slot */
    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs               = (gpio_num_t)cfg->cs_pin;
    slot_config.host_id               = (spi_host_device_t)host.slot;

    /* Mount filesystem */
    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed =
            false,      // Don’t format if mounting fails; just return an error.
        .max_files = 5, // Maximum simultaneously open files via VFS/FATFS.
        .allocation_unit_size =
            16 * 1024}; // FAT cluster (allocation unit) size in bytes; larger
                        // clusters improve sequential I/O but waste space on
                        // many small files

    sdmmc_card_t* card;
    ret = esp_vfs_fat_sdspi_mount(SD_DRV_MOUNT_POINT, &host, &slot_config,
                                  &mount_config, &card);

    if (ret != ESP_OK)
    {
        if (ret == ESP_FAIL)
        {
            BASE_LOG(cfg->log, BASE_LOG_ERROR, "Failed to mount filesystem");
        }
        else
        {
            BASE_LOG(cfg->log, BASE_LOG_ERROR,
                     "Failed to initialize SD card (%s)", esp_err_to_name(ret));
        }
        spi_bus_free((spi_host_device_t)host.slot);
        return SD_DRV_ERROR;
    }

    /* Save to singleton state */
    s_dev.card        = card;
    s_dev.host        = host;
    s_dev.initialized = true;

    BASE_LOG(s_dev.log, BASE_LOG_INFO, "open: mounted at %d kHz",
             host.max_freq_khz);

    return SD_DRV_OK;
}

int sd_drv_open_file(const char* path, FILE** file)
{
    if (path == NULL || file == NULL || s_dev.initialized == false)
    {
        BASE_LOG(s_dev.log, BASE_LOG_ERROR, "SD card not initialized");
        return SD_DRV_ERROR;
    }

    /* Build full path (assuming path starts with /) */
    char full_path[SD_DRV_MAX_PATH_LEN];
    snprintf(full_path, sizeof(full_path), "%s%s", SD_DRV_MOUNT_POINT, path);

    /* Open file for reading */
    *file = fopen(full_path, "rb");

    if (*file == NULL)
    {
        BASE_LOG(s_dev.log, BASE_LOG_ERROR, "Failed to open file: %s",
                 full_path);
        return SD_DRV_ERROR;
    }

    BASE_LOG(s_dev.log, BASE_LOG_INFO, "File opened: %s", full_path);
    return SD_DRV_OK;
}

int sd_drv_read(FILE* file, uint8_t* buffer, size_t len)
{
    if (file == NULL || buffer == NULL)
    {
        return SD_DRV_ERROR;
    }

    size_t bytes_read = fread(buffer, 1, len, file);

    if (bytes_read == 0 && ferror(file) != 0)
    {
        return SD_DRV_ERROR;
    }

    return (int)bytes_read;
}

int sd_drv_seek(FILE* file, size_t pos)
{
    if (file == NULL)
    {
        return SD_DRV_ERROR;
    }

    if (fseek(file, pos, SEEK_SET) != 0)
    {
        return SD_DRV_ERROR;
    }

    return SD_DRV_OK;
}

int sd_drv_close_file(FILE* file)
{
    if (file == NULL)
    {
        return SD_DRV_ERROR;
    }

    if (0 != fclose(file))
    {
        return SD_DRV_ERROR;
    }

    return SD_DRV_OK;
}

int sd_drv_close(void)
{
    if (s_dev.initialized == false)
    {
        return SD_DRV_ERROR;
    }

    int result = SD_DRV_OK;

    /* Unmount filesystem */
    esp_err_t ret = esp_vfs_fat_sdcard_unmount(SD_DRV_MOUNT_POINT, s_dev.card);
    if (ret != ESP_OK)
    {
        BASE_LOG(s_dev.log, BASE_LOG_ERROR, "Failed to unmount filesystem (%s)",
                 esp_err_to_name(ret));
        result = SD_DRV_ERROR;
    }

    /* Free SPI bus */
    ret = spi_bus_free((spi_host_device_t)s_dev.host.slot);
    if (ret != ESP_OK)
    {
        BASE_LOG(s_dev.log, BASE_LOG_ERROR, "Failed to free SPI bus (%s)",
                 esp_err_to_name(ret));
        result = SD_DRV_ERROR;
    }

    s_dev.initialized = false;
    s_dev.card        = NULL;

    if (result == SD_DRV_OK)
    {
        BASE_LOG(s_dev.log, BASE_LOG_INFO, "SD card unmounted");
    }

    return result;
}

/* ###### Private functions implementation ###### */
