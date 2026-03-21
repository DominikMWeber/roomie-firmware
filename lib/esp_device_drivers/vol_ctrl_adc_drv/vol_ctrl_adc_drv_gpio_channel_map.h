/** @file vol_ctrl_adc_drv_gpio_channel_map.h
 *
 * @brief GPIO to ADC1 channel mapping for ESP32-S3.
 *
 * @par COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

#ifndef __VOL_CTRL_ADC_DRV_GPIO_CHANNEL_MAP_H__
#define __VOL_CTRL_ADC_DRV_GPIO_CHANNEL_MAP_H__

#ifdef __cplusplus
extern "C"
{
#endif

#include "driver/adc.h"

#if CONFIG_IDF_TARGET_ESP32S3

/* GPIO to ADC1 channel mapping for ESP32-S3 */
#define VOL_CTRL_ADC_GPIO_1_CHANNEL ADC1_CHANNEL_0
#define VOL_CTRL_ADC_GPIO_2_CHANNEL ADC1_CHANNEL_1
#define VOL_CTRL_ADC_GPIO_3_CHANNEL ADC1_CHANNEL_2
#define VOL_CTRL_ADC_GPIO_4_CHANNEL ADC1_CHANNEL_3
#define VOL_CTRL_ADC_GPIO_5_CHANNEL ADC1_CHANNEL_4
#define VOL_CTRL_ADC_GPIO_6_CHANNEL ADC1_CHANNEL_5
#define VOL_CTRL_ADC_GPIO_7_CHANNEL ADC1_CHANNEL_6
#define VOL_CTRL_ADC_GPIO_8_CHANNEL ADC1_CHANNEL_7
#define VOL_CTRL_ADC_GPIO_9_CHANNEL ADC1_CHANNEL_8
#define VOL_CTRL_ADC_GPIO_10_CHANNEL ADC1_CHANNEL_9

    /**
     * @brief Maps GPIO pin to ADC1 channel for ESP32-S3.
     *
     * @param[in]  gpio_pin GPIO pin number
     * @param[out] channel  Pointer to store the ADC1 channel
     *
     * @return  0 (success) or -1 (invalid pin)
     */
    static inline int vol_ctrl_adc_gpio_to_channel(int gpio_pin, adc1_channel_t *channel)
    {
        if (channel == NULL)
        {
            return -1;
        }

        switch (gpio_pin)
        {
        case 1:
            *channel = VOL_CTRL_ADC_GPIO_1_CHANNEL;
            return 0;
        case 2:
            *channel = VOL_CTRL_ADC_GPIO_2_CHANNEL;
            return 0;
        case 3:
            *channel = VOL_CTRL_ADC_GPIO_3_CHANNEL;
            return 0;
        case 4:
            *channel = VOL_CTRL_ADC_GPIO_4_CHANNEL;
            return 0;
        case 5:
            *channel = VOL_CTRL_ADC_GPIO_5_CHANNEL;
            return 0;
        case 6:
            *channel = VOL_CTRL_ADC_GPIO_6_CHANNEL;
            return 0;
        case 7:
            *channel = VOL_CTRL_ADC_GPIO_7_CHANNEL;
            return 0;
        case 8:
            *channel = VOL_CTRL_ADC_GPIO_8_CHANNEL;
            return 0;
        case 9:
            *channel = VOL_CTRL_ADC_GPIO_9_CHANNEL;
            return 0;
        case 10:
            *channel = VOL_CTRL_ADC_GPIO_10_CHANNEL;
            return 0;
        default:
            return -1;
        }
    }

#else
#error "This driver is only supported on ESP32-S3"
#endif

#ifdef __cplusplus
}
#endif

#endif /* __VOL_CTRL_ADC_DRV_GPIO_CHANNEL_MAP_H__ */
