/** @file spk_drv.h
 *
 * @brief HAL driver for the MAX98357a speaker amplifier with I2S interface.
 * This speaker driver uses one port of the I2S audio interface for each instance.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __SPK_DRV_H__
#define __SPK_DRV_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Includes ###### */
#include <driver/i2s.h>

/* ###### Public defines ###### */
#define SPK_DRV_OK 0     ///< Simple HAL level error: OK!
#define SPK_DRV_ERROR -1 ///< Simple HAL level error: ERROR!

    /* ###### Public variables and structs ###### */

    /**
     * @brief Struct for configuring the speaker driver instance.
     */
    typedef struct
    {
        i2s_port_t port;           ///< I2S port (0 or 1 on ESP32).
        i2s_channel_fmt_t channel; ///< I2S channel for left, right or stereo.
        int bck_pin;               ///< GPIO pin for bus clock for speaker.
        int ws_pin;                ///< GPIO pin for word select for speaker.
        int data_out_pin;          ///< GPIO pin for output data for speaker.
        int sample_rate;           ///< Sample rate for speaker in 1/s.

    } spk_drv_config_t;

    /**
     * @brief Struct for handling the speaker driver instance.
     */
    typedef struct
    {
        i2s_port_t port; ///< I2S port (0 or 1 on ESP32).

    } spk_drv_t;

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
    int spk_drv_open(spk_drv_t *dev, const spk_drv_config_t *cfg);

    /**
     * @brief   Writes 512 samples (NOTE: not bytes!) from the the provided buffer to the I2S interface.
     *          NOTE: This function extends an 256 elements mono buffer to an 512 elements stereo buffer with 2x mono channels.
     *          NOTE: Be sure to use the correct channel configuration (left, right or stereo).
     *
     * @param[in]   dev         Driver instance struct
     * @param[in]   spk_buffer  Buffer with 256 elements for reading the audio samples
     */
    void spk_drv_write_256_to_512(const spk_drv_t *dev, const int16_t *spk_buffer);

    /**
     * @brief   Writes 256 samples (NOTE: not bytes!) from the provided buffer to the I2S interface.
     *          NOTE: Be sure to use the correct channel configuration (left, right or stereo).
     *
     * @param[in]   dev         Driver instance struct
     * @param[in]   spk_buffer  Buffer with 256 elements for reading the audio samples
     */
    void spk_drv_write_256(const spk_drv_t *dev, const int16_t *spk_buffer);

    /**
     * @brief   Clears the I2S DMA buffer of the speaker to remove residual audio data.
     *
     * @param[in] dev Driver instance struct
     * 
     * @return  Error code (0 or -1)
     */
    int spk_drv_clear_dma_buffer(const spk_drv_t *dev);

    /**
     * @brief   Closes the spekaer driver.
     *
     * @param[out]  dev Driver instance struct
     *
     * @return  Error code (0 or -1)
     */
    int spk_drv_close(spk_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __SPK_DRV_H__ */

/*** end of file ***/
