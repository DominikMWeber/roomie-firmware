/** @file sd_drv.h
 *
 * @brief HAL driver for reading files from a SD card module via SPI.
 *        Currently supports read-only operations.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __SD_DRV__H__
#define __SD_DRV__H__

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdspi_host.h"
#include "base_log.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Global defines and switches ###### */
#define SD_DRV_OK 0
#define SD_DRV_ERROR -1

#define SD_DRV_MAX_PATH_LEN 256

    /* ###### Global variables and structs ###### */

    /**
     * @brief Struct for configuring the SD card driver instance.
     */
    typedef struct
    {
        int miso_pin;     ///< MISO (Master In Slave Out) GPIO pin number
        int mosi_pin;     ///< MOSI (Master Out Slave In) GPIO pin number
        int clk_pin;      ///< Clock (CLK) GPIO pin number
        int cs_pin;       ///< Chip Select (CS) GPIO pin number
        int max_freq_khz; ///< SPI clock frequency in kHz for normal operation (e.g., 20000 for 20MHz)
        base_log_t log;   ///< Logging handle for driver messages

    } sd_drv_config_t;

    /**
     * @brief Struct for handling the SD card driver instance.
     * Represents the SD card mount and SPI bus (card initialization only, not file storage).
     */
    typedef struct
    {
        sdmmc_card_t *card; ///< SD card object returned by ESP-IDF
        sdmmc_host_t host;  ///< SPI host configuration
        base_log_t log;     ///< Logging handle for driver messages
        bool initialized;   ///< Initialization state flag

    } sd_drv_t;

    /* ###### Header functions ###### */

    /**
     * @brief Initializes SD card with SPI interface.
     *
     * @param[out] dev  Driver instance
     * @param[in]  cfg  Configuration
     *
     * @return Error code (0 or -1)
     */
    int sd_drv_open(sd_drv_t *dev, const sd_drv_config_t *cfg);

    /**
     * @brief Opens a file on the SD card for reading.
     *
     * @param[in]  dev  Driver instance (SD card must be initialized)
     * @param[in]  path Path to the file relative to mount point (e.g., "/file.txt")
     * @param[out] file FILE pointer on success
     *
     * @return Error code (0 or -1)
     */
    int sd_drv_open_file(sd_drv_t *dev, const char *path, FILE **file);

    /**
     * @brief Reads bytes from an open file.
     *
     * @param[in]  file   FILE pointer from sd_drv_open_file()
     * @param[out] buffer Buffer to fill
     * @param[in]  len    Number of bytes to read
     *
     * @return Number of bytes actually read, or -1 on error
     */
    int sd_drv_read(FILE *file, uint8_t *buffer, size_t len);

    /**
     * @brief Sets the file read pointer to the given position.
     *
     * @param[in] file FILE pointer from sd_drv_open_file()
     * @param[in] pos  Byte offset from start of file
     *
     * @return Error code (0 or -1)
     */
    int sd_drv_seek(FILE *file, size_t pos);

    /**
     * @brief Closes an open file.
     *
     * @param[in] file FILE pointer from sd_drv_open_file()
     *
     * @return Error code (0 or -1)
     */
    int sd_drv_close_file(FILE *file);

    /**
     * @brief Closes SD card and unmounts filesystem.
     *
     * @param[inout] dev Driver instance
     *
     * @return Error code (0 or -1)
     */
    int sd_drv_close(sd_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __SD_DRV__H__ */