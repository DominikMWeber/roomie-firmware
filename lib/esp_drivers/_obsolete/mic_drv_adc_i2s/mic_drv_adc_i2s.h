/** @file mic_drv_adc_i2s.h
 *
 * @brief HAL driver for microphones with analog output using the ESP32 ADC via I2S interface.
 * This driver uses the internal ADC of the ESP32 in combination with the I2S peripheral (ADC-DMA mode)
 * to continuously capture analog microphone data with low CPU load.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __MIC_DRV_ADC_I2S_H__
#define __MIC_DRV_ADC_I2S_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Includes ###### */
#include <driver/i2s.h>
#include <driver/adc.h>

/* ###### Global defines and switches ###### */
#define MIC_DRV_ADC_I2S_OK 0     ///< Simple HAL level error: OK!
#define MIC_DRV_ADC_I2S_ERROR -1 ///< Simple HAL level error: ERROR!

    /* ###### Global variables and structs ###### */

    /**
     * @brief Struct for configuring the ADC microphone driver instance.
     */
    typedef struct
    {
        i2s_port_t port;       ///< I2S port (0 or 1 on ESP32).
        adc_unit_t adc_unit;   ///< ADC unit used for sampling (ADC_UNIT_1 or ADC_UNIT_2).
        adc_channel_t channel; ///< ADC channel corresponding to GPIO pin (e.g. ADC1_CHANNEL_0 for GPIO36).
        int sample_rate;       ///< Sampling rate for the ADC in Hz.
        float dc_bias_voltage; ///< DC bias voltage of microphone in volts (e.g. 1.25 for MAX9814).

    } mic_drv_adc_i2s_config_t;

    /**
     * @brief Struct for handling the ADC microphone driver instance.
     */
    typedef struct
    {
        i2s_port_t port;       ///< I2S port used for ADC sampling.
        adc_unit_t adc_unit;   ///< ADC unit used.
        adc_channel_t channel; ///< ADC channel used.
        uint16_t dc_offset;    ///< Calculated DC offset in ADC counts to subtract from samples.

    } mic_drv_adc_i2s_t;

    /* ###### Header functions ###### */

    /**
     * @brief   Opens and configures the microphone driver with internal ADC via I2S interface.
     *          Copies relevant configuration fields to the driver instance struct and sets up
     *          the I2S peripheral for continuous ADC DMA sampling.
     *
     * @param[out] dev  Driver instance struct
     * @param[in]  cfg  Configuration struct
     *
     * @return  Error code (0 or -1)
     */
    int mic_drv_adc_i2s_open(mic_drv_adc_i2s_t *dev, const mic_drv_adc_i2s_config_t *cfg);

    /**
     * @brief   Reads 256 samples (NOTE: not bytes!) from the I2S ADC DMA buffer to the provided buffer.
     *          NOTE: This function converts the unsigned 12-bit ADC samples into signed 16-bit values
     *          centered around zero for audio signal processing.
     *
     * @param[in]  dev         Driver instance struct
     * @param[out] mic_buffer  Buffer with 256 elements for storing the audio samples
     */
    void mic_drv_adc_i2s_read_256(const mic_drv_adc_i2s_t *dev, int16_t *mic_buffer);

    /**
     * @brief Clears (resets) the I2S DMA buffer of the ADC microphone driver.
     *
     * This function can be used to discard any old or residual ADC samples
     * remaining in the DMA buffer. It calls the ESP-IDF function `i2s_zero_dma_buffer()`
     * internally to reset the DMA ring buffer associated with the I2S peripheral.
     *
     * Although the ADC I2S mode automatically refreshes its DMA buffer upon
     * reinitialization, this function provides a manual flush option to ensure
     * clean sample acquisition after long idle periods or during mode changes.
     *
     * @param[in] dev   Microphone driver instance
     *
     * @return  Error code (0 or -1)
     * @retval  MIC_DRV_ADC_I2S_OK     Operation successful
     * @retval  MIC_DRV_ADC_I2S_ERROR  Invalid parameter or I2S error
     */
    int mic_drv_adc_i2s_clear_dma_buffer(const mic_drv_adc_i2s_t *dev);

    /**
     * @brief   Closes the microphone driver and disables the I2S ADC interface.
     *
     * @param[in] dev  Driver instance struct
     *
     * @return  Error code (0 or -1)
     */
    int mic_drv_adc_i2s_close(const mic_drv_adc_i2s_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __MIC_DRV_ADC_I2S_H__ */

/*** end of file ***/
