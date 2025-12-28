/** @file mic_drv_timer_adc.h
 *
 * @brief HAL driver for microphone using timer-based ADC sampling.
 * Uses hardware timer for precise sample timing to eliminate I2S-ADC jitter.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __MIC_DRV_TIMER_ADC_H__
#define __MIC_DRV_TIMER_ADC_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Includes ###### */
#include <driver/adc.h>
#include <stdbool.h>

/* ###### Public defines ###### */
#define MIC_DRV_TIMER_ADC_OK 0     ///< Simple HAL level error: OK!
#define MIC_DRV_TIMER_ADC_ERROR -1 ///< Simple HAL level error: ERROR!

    /* ###### Public variables and structs ###### */

    /**
     * @brief Struct for configuring the timer-based ADC microphone driver.
     */
    typedef struct
    {
        adc_unit_t adc_unit;   ///< ADC unit (ADC_UNIT_1 or ADC_UNIT_2).
        adc_channel_t channel; ///< ADC channel for microphone input.
        int sample_rate;       ///< Sample rate in Hz.
        float dc_bias_voltage; ///< Expected DC bias voltage of microphone.

    } mic_drv_timer_adc_config_t;

    /**
     * @brief Struct for handling the timer-based ADC microphone driver.
     */
    typedef struct
    {
        adc_unit_t adc_unit;   ///< ADC unit.
        adc_channel_t channel; ///< ADC channel.
        uint16_t dc_offset;    ///< DC offset in ADC counts.
        bool initialized;      ///< Driver initialization status.

    } mic_drv_timer_adc_t;

    /* ###### Public functions ###### */

    /**
     * @brief   Opens and configures the timer-based ADC microphone driver.
     *
     * @param[out]  dev     Driver instance struct
     * @param[in]   cfg     Configuration struct
     *
     * @return  Error code (0 or -1)
     */
    int mic_drv_timer_adc_open(mic_drv_timer_adc_t *dev, const mic_drv_timer_adc_config_t *cfg);

    /**
     * @brief   Reads 256 samples from the microphone using timer-based ADC.
     *          Provides precise timing without I2S-ADC jitter.
     *
     * @param[in]   dev         Driver instance struct
     * @param[out]  mic_buffer  Buffer for 256 audio samples
     */
    void mic_drv_timer_adc_read_256(const mic_drv_timer_adc_t *dev, int16_t *mic_buffer);

    /**
     * @brief   Closes the timer-based ADC microphone driver.
     *
     * @param[out]  dev Driver instance struct
     *
     * @return  Error code (0 or -1)
     */
    int mic_drv_timer_adc_close(mic_drv_timer_adc_t *dev);

    /**
     * @brief   Get buffer status for diagnostics.
     *
     * @param[in]   dev Driver instance struct
     * @param[out]  available_samples Number of samples available for reading
     * @param[out]  buffer_usage_percent Buffer fill percentage (0-100)
     *
     * @return  true if buffer overflow occurred since last check
     */
    bool mic_drv_timer_adc_get_buffer_status(const mic_drv_timer_adc_t *dev,
                                             uint16_t *available_samples,
                                             uint8_t *buffer_usage_percent);

#ifdef __cplusplus
}
#endif

#endif /* __MIC_DRV_TIMER_ADC_H__ */

/*** end of file ***/