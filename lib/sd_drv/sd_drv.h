/** @file sd_drv.h
 *
 * @brief HAL driver for accessing a SD card module via SPI.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __SD_DRV__H__
#define __SD_DRV__H__

#include <Arduino.h>
#include <FS.h>
#include <SD.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Global defines and switches ###### */
#define SD_DRV_OK 0
#define SD_DRV_ERROR -1

    /* ###### Global variables and structs ###### */

    /**
     * @brief Struct for configuring the SD card driver instance.
     */
    typedef struct
    {
        int cs_pin;

    } sd_drv_config_t;

    /**
     * @brief Struct for handling the SD card driver instance.
     */
    typedef struct
    {
        int cs_pin;
        File file;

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
     * @param[inout] dev Driver instance
     * @param[in]    path Path to the file
     *
     * @return Error code (0 or -1)
     */
    int sd_drv_open_file(sd_drv_t *dev, const char *path);

    /**
     * @brief Reads bytes from the open file.
     *
     * @param[in]  dev Driver instance
     * @param[out] buffer Buffer to fill
     * @param[in]  len Number of bytes to read
     *
     * @return Number of bytes actually read, or -1 on error
     */
    int sd_drv_read(sd_drv_t *dev, uint8_t *buffer, size_t len);

    /**
     * @brief Sets the file read pointer to the given position.
     *
     * @param[inout] dev Driver instance
     * @param[in]    pos Byte offset from start of file
     *
     * @return Error code (0 or -1)
     */
    int sd_drv_seek(sd_drv_t *dev, size_t pos);

    /**
     * @brief Closes the open file.
     *
     * @param[inout] dev Driver instance
     */
    void sd_drv_close_file(sd_drv_t *dev);

    /**
     * @brief Closes SD card (optional here).
     *
     * @param[inout] dev Driver instance
     */
    void sd_drv_close(sd_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __SD_DRV__H__ */
