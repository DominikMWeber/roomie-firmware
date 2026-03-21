/** @file vol_ctrl_adc_drv.h
 *
 * @brief HAL driver for a potentiometer-based volume control via ADC.
 *
 * Features:
 * - Singleton driver instance
 * - GPIO to ADC channel mapping handled internally
 * - Uses ADC1 internally to avoid ADC2 resource conflicts
 * - Normalized output level from 0.0 to 1.0
 *
 * @par COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

#ifndef __VOL_CTRL_ADC_DRV__H__
#define __VOL_CTRL_ADC_DRV__H__

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdbool.h>
#include "driver/adc.h"
#include "base_log.h"

    /* ###### Global defines and switches ###### */
#define VOL_CTRL_ADC_DRV_OK 0
#define VOL_CTRL_ADC_DRV_ERROR -1

    /* ###### Global variables and structs ###### */
    /**
     * @brief Struct for configuring the volume control driver instance.
     */
    typedef struct
    {
        int gpio_pin;   ///< GPIO pin connected to the potentiometer wiper
        base_log_t log; ///< Logging interface, provided by application code

    } vol_ctrl_adc_drv_config_t;

    /**
     * @brief Struct for handling the volume control driver instance.
     */
    typedef struct
    {
        int gpio_pin;           ///< GPIO pin connected to the potentiometer wiper
        adc1_channel_t channel; ///< ADC1 channel resolved from gpio_pin
        bool initialized;       ///< Initialization flag
        base_log_t log;         ///< Logging interface

    } vol_ctrl_adc_drv_t;

    /* ###### Header functions ###### */

    /**
     * @brief   Opens and configures the volume control ADC driver.
     *          Copies relevant configuration fields to the driver instance struct.
     *          Singleton driver: only one instance can be active at a time.
     *
     * @param[out]  dev Driver instance struct
     * @param[in]   cfg Configuration struct
     *
     * @return  VOL_CTRL_ADC_DRV_OK (0) on success, VOL_CTRL_ADC_DRV_ERROR (-1) on failure
     */
    int vol_ctrl_adc_drv_open(vol_ctrl_adc_drv_t *dev, const vol_ctrl_adc_drv_config_t *cfg);

    /**
     * @brief   Closes the volume control ADC driver and releases all resources.
     *
     * @param[in]  dev Driver instance struct
     *
     * @return  VOL_CTRL_ADC_DRV_OK (0) on success, VOL_CTRL_ADC_DRV_ERROR (-1) on failure
     */
    int vol_ctrl_adc_drv_close(vol_ctrl_adc_drv_t *dev);

    /**
     * @brief   Reads the current potentiometer level as a normalized value.
     *
     * @param[in]  dev Driver instance struct
     *
     * @return  Value in range 0.0 to 1.0, or 0.0 on failure
     */
    float vol_ctrl_adc_drv_read_level(const vol_ctrl_adc_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __VOL_CTRL_ADC_DRV__H__ */