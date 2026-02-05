/** @file pcm1808_drv.h
 *
 * @brief HAL driver for the PCM1808 ADC with I2S interface.
 * This driver assumes the PCM1808 devboard provides an onboard oscillator and runs the ADC as I2S clock master.
 * The ESP32 is configured as I2S SLAVE receiver.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

#ifndef __PCM1808_DRV_H__
#define __PCM1808_DRV_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Includes ###### */
#include <driver/i2s.h>
#include <driver/gpio.h>
#include "base_log.h"

    /* ###### Global defines and switches ###### */
#define PCM1808_DRV_OK 0     ///< Simple HAL level error: OK!
#define PCM1808_DRV_ERROR -1 ///< Simple HAL level error: ERROR!

    /* ###### Configuration constants ###### */
#define PCM1808_DRV_MIN_GAIN_SHIFT 0  ///< Minimum gain shift value
#define PCM1808_DRV_MAX_GAIN_SHIFT 16 ///< Maximum gain shift value

    /* ###### Gain presets for easy configuration ###### */
#define PCM1808_DRV_GAIN_1X 8  ///< 1x gain (original level)
#define PCM1808_DRV_GAIN_2X 7  ///< 2x gain boost
#define PCM1808_DRV_GAIN_4X 6  ///< 4x gain boost
#define PCM1808_DRV_GAIN_8X 5  ///< 8x gain boost
#define PCM1808_DRV_GAIN_16X 4 ///< 16x gain boost
#define PCM1808_DRV_GAIN_64X 2 ///< 64x gain boost (very high, may cause saturation)

#define PCM1808_DRV_SAMPLE_LEN_256 256 // Application read size in samples

    /* ###### Global variables and structs ###### */

    /**
     * @brief PCM1808 master clock ratio selection via MD1/MD0.
     *
     * With 12.288 MHz oscillator:
     *  - 256fs -> 48 kHz
     *  - 384fs -> 32 kHz
     *  - 512fs -> 24 kHz
     */
    typedef enum
    {
        PCM1808_DRV_MSTR_512FS = 0,
        PCM1808_DRV_MSTR_384FS,
        PCM1808_DRV_MSTR_256FS

    } pcm1808_drv_master_ratio_t;

    /**
     * @brief PCM1808 format selection via FMT pin.
     *  - 0: I2S, 24-bit
     *  - 1: Left-justified, 24-bit
     */
    typedef enum
    {
        PCM1808_DRV_FMT_I2S_24 = 0,
        PCM1808_DRV_FMT_LJ_24

    } pcm1808_drv_format_t;

    /**
     * @brief Struct for configuring the PCM1808 driver instance.
     */
    typedef struct
    {
        i2s_port_t port;

        /* I2S pins (PCM1808 -> ESP32) */
        int bck_pin;
        int ws_pin;
        int data_in_pin;

        /* Optional control pins (only used if configure_ctrl_pins == true) */
        bool configure_ctrl_pins;
        int fmt_pin;
        int md0_pin;
        int md1_pin;

        int sample_rate;
        int gain_shift;
        pcm1808_drv_master_ratio_t md_ratio;
        pcm1808_drv_format_t format;

        base_log_t log;

    } pcm1808_drv_config_t;

    /**
     * @brief Struct for handling the PCM1808 driver instance.
     */
    typedef struct
    {
        i2s_port_t port;  ///< I2S port (0 or 1 on ESP32).
        int gain_shift;   ///< Stored gain shift value from configuration
        base_log_t log;   ///< Logging interface, provided by application code
        bool initialized; ///< Initialization state flag

    } pcm1808_drv_t;

    /* ###### Header functions ###### */

    /**
     * @brief   Opens and configures the PCM1808 driver with I2S interface.
     *          Configures the control pins (FMT/MD0/MD1) and installs the I2S driver in SLAVE RX mode.
     *          Copies relevant configuration fields to the driver instance struct.
     *
     * @param[out]  dev     Driver instance struct
     * @param[in]   cfg     Configuration struct
     *
     * @return  Error code (0 or -1)
     */
    int pcm1808_drv_open(pcm1808_drv_t *dev, const pcm1808_drv_config_t *cfg);

    /**
     * @brief   Reads 256 samples (NOTE: not bytes!) from the I2S interface to the provided buffer.
     *          NOTE: This function converts the signed 24 bit audio samples to signed 16 bit values (decent enough quality).
     *          NOTE: Uses I2S_CHANNEL_FMT_ONLY_LEFT (as requested).
     *
     * @param[in]   dev         Driver instance struct
     * @param[out]  adc_buffer  Buffer with 256 elements for storing the audio samples
     *
     * @return  Error code (0 or -1)
     */
    int pcm1808_drv_read_256(const pcm1808_drv_t *dev, int16_t *adc_buffer);

    /**
     * @brief Clears the I2S DMA buffer of the PCM1808 driver.
     *
     * @param[in] dev PCM1808 driver instance
     *
     * @return Error code (0 or -1)
     */
    int pcm1808_drv_clear_dma_buffer(const pcm1808_drv_t *dev);

    /**
     * @brief   Closes the PCM1808 driver.
     *
     * @param[in]  dev Driver instance struct
     *
     * @return  Error code (0 or -1)
     */
    int pcm1808_drv_close(pcm1808_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __PCM1808_DRV_H__ */
