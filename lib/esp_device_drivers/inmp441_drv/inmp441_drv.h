/** @file inmp441_drv.h
 *
 * @brief HAL driver for the INMP441 MEMS microphone with I2S interface.
 * This microphone driver uses one port of the I2S audio interface for each instance.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __INMP441_DRV_H__
#define __INMP441_DRV_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Includes ###### */
#include <driver/i2s.h>
#include "base_log.h"

    /* ###### Global defines and switches ###### */
#define INMP441_DRV_OK 0     ///< Simple HAL level error: OK!
#define INMP441_DRV_ERROR -1 ///< Simple HAL level error: ERROR!

    /* ###### Configuration constants ###### */
#define INMP441_DRV_MIN_GAIN_SHIFT 0  ///< Minimum gain shift value
#define INMP441_DRV_MAX_GAIN_SHIFT 16 ///< Maximum gain shift value

    /* ###### Gain presets for easy configuration ###### */
#define INMP441_DRV_GAIN_1X 8  ///< 1x gain (original level)
#define INMP441_DRV_GAIN_2X 7  ///< 2x gain boost
#define INMP441_DRV_GAIN_4X 6  ///< 4x gain boost
#define INMP441_DRV_GAIN_8X 5  ///< 8x gain boost
#define INMP441_DRV_GAIN_16X 4 ///< 16x gain boost (recommended for quiet mics)
#define INMP441_DRV_GAIN_64X 2 ///< 64x gain boost (very high, may cause saturation)

    /* ###### Global variables and structs ###### */

    /**
     * @brief Struct for configuring the microphone driver instance.
     */
    typedef struct
    {
        i2s_port_t port; ///< I2S port (0 or 1 on ESP32).
        int bck_pin;     ///< GPIO pin for bus clock for microphone.
        int ws_pin;      ///< GPIO pin for word select for microphone.
        int data_in_pin; ///< GPIO pin for input data for microphone.
        int sample_rate; ///< Sample rate for microphone in 1/s.
        int gain_shift;  ///< Gain control: Use gain preset defines above
        base_log_t log;  ///< Logging interface, provided by application code

    } inmp441_drv_config_t;

    /**
     * @brief Struct for handling the microphone driver instance.
     */
    typedef struct
    {
        i2s_port_t port;  ///< I2S port (0 or 1 on ESP32).
        int gain_shift;   ///< Stored gain shift value from configuration
        base_log_t log;   ///< Logging interface, provided by application code
        bool initialized; ///< Initialization state flag

    } inmp441_drv_t;

    /* ###### Header functions ###### */

    /**
     * @brief   Opens and configures the microphone driver with I2S interface.
     *          Copies relevant configuration fields to the driver instance struct.
     *
     * @param[out]  dev     Driver instance struct
     * @param[in]   cfg  Configuration struct
     *
     * @return  Error code (0 or -1)
     */
    int inmp441_drv_open(inmp441_drv_t *dev, const inmp441_drv_config_t *cfg);

    /**
     * @brief   Reads 256 samples (NOTE: not bytes!) from the I2S interface to the provided buffer.
     *          NOTE: This function converts the signed 24 bit audio samples to signed 16 bit values (decent enough quality).
     *          NOTE: This function applies a noise threshold to the audio samples to avoid echoes.
     *
     * @param[in]   dev         Driver instance struct
     * @param[out]  mic_buffer  Buffer with 256 elements for storing the audio samples
     *
     * @return  Error code (0 or -1)
     */
    int inmp441_drv_read_256(const inmp441_drv_t *dev, int16_t *mic_buffer);

    /**
     * @brief Clears the I2S DMA buffer of the microphone driver.
     *
     * @param[in] dev Microphone driver instance
     *
     * @return Error code (0 or -1)
     */
    int inmp441_drv_clear_dma_buffer(const inmp441_drv_t *dev);

    /**
     * @brief   Closes the microphone driver.
     *
     * @param[in]  dev Driver instance struct
     *
     * @return  Error code (0 or -1)
     */
    int inmp441_drv_close(inmp441_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __INMP441_DRV_H__ */

/*** end of file ***/
