/** @file max98357a_drv.h
 *
 * @brief HAL driver for MAX98357A I2S Class-D amplifier.
 * Provides I2S audio output with optional SD_MODE pin control.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __MAX98357A_DRV_H__
#define __MAX98357A_DRV_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Includes ###### */
#include <driver/i2s.h>
#include <stdbool.h>
#include "base_log.h"

/* ###### Public defines ###### */
#define MAX98357A_DRV_OK 0     ///< Simple HAL level error: OK!
#define MAX98357A_DRV_ERROR -1 ///< Simple HAL level error: ERROR!

    /**
     * MAX98357A SD_MODE pin logic:
     *
     * SD_MODE = HIGH -> normal operation
     * SD_MODE = LOW  -> amplifier shutdown
     */

    /* ###### Public variables and structs ###### */

    /**
     * @brief Struct for configuring the speaker driver instance.
     */
    typedef struct
    {
        i2s_port_t port;    ///< I2S port (0 or 1 on ESP32).
        int bck_pin;        ///< GPIO pin for bus clock for speaker.
        int ws_pin;         ///< GPIO pin for word select for speaker.
        int data_out_pin;   ///< GPIO pin for output data for speaker.
        int sd_mode_pin;    ///< GPIO pin for MAX98357A SD_MODE control.
        bool start_enabled; ///< Initial speaker state: true = normal operation, false = shutdown.
        int sample_rate;    ///< Sample rate for speaker in 1/s.
        base_log_t log;     ///< Logging interface, provided by application code

    } max98357a_drv_config_t;

    /**
     * @brief Struct for handling the speaker driver instance.
     */
    typedef struct
    {
        i2s_port_t port;  ///< I2S port (0 or 1 on ESP32).
        int sd_mode_pin;  ///< GPIO pin for SD_MODE control.
        base_log_t log;   ///< Logging interface, provided by application code
        bool initialized; ///< Initialization state flag

    } max98357a_drv_t;

    /* ###### Public functions ###### */

    /**
     * @brief   Opens and configures the speaker driver with I2S interface.
     *          Copies relevant configuration fields to the driver instance struct.
     *
     * @param[out]  dev     Driver instance struct
     * @param[in]   cfg  Configuration struct
     *
     * @return  Error code (0 or -1)
     */
    int max98357a_drv_open(max98357a_drv_t *dev, const max98357a_drv_config_t *cfg);

    /**
     * @brief   Writes 512 samples (NOTE: not bytes!) from the the provided buffer to the I2S interface.
     *          NOTE: This function extends an 256 elements mono buffer to an 512 elements stereo buffer with 2x mono channels.
     *          NOTE: Be sure to use the correct channel configuration (left, right or stereo).
     *
     * @param[in]   dev         Driver instance struct
     * @param[in]   spk_buffer  Buffer with 256 elements for reading the audio samples
     */
    void max98357a_drv_write_256_to_512(const max98357a_drv_t *dev, const int16_t *spk_buffer);

    /**
     * @brief   Writes 256 samples (NOTE: not bytes!) from the provided buffer to the I2S interface.
     *          NOTE: Be sure to use the correct channel configuration (left, right or stereo).
     *
     * @param[in]   dev         Driver instance struct
     * @param[in]   spk_buffer  Buffer with 256 elements for reading the audio samples
     */
    void max98357a_drv_write_256(const max98357a_drv_t *dev, const int16_t *spk_buffer);

    /**
     * @brief   Clears the I2S DMA buffer of the speaker to remove residual audio data.
     *
     * @param[in] dev Driver instance struct
     *
     * @return  Error code (0 or -1)
     */
    int max98357a_drv_clear_dma_buffer(const max98357a_drv_t *dev);

    /**
     * @brief   Controls the MAX98357A SD_MODE pin.
     *
     *          enabled = true  -> SD_MODE HIGH  -> normal operation
     *          enabled = false -> SD_MODE LOW   -> amplifier shutdown
     *
     * @param[in] dev Driver instance struct
     * @param[in] enabled Speaker enable state
     *
     * @return  Error code (0 or -1)
     */
    int max98357a_drv_set_enabled(max98357a_drv_t *dev, bool enabled);

    /**
     * @brief   Closes the speaker driver.
     *
     * @param[out]  dev Driver instance struct
     *
     * @return  Error code (0 or -1)
     */
    int max98357a_drv_close(max98357a_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __MAX98357A_DRV_H__ */

/*** end of file ***/
