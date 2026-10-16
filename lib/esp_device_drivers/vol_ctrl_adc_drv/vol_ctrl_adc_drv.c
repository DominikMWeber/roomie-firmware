/** @file vol_ctrl_adc_drv.c
 *
 * @brief Implementation of the potentiometer-based volume control ADC driver.
 *
 * @par COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "vol_ctrl_adc_drv.h"
#include "driver/gpio.h"
#include "vol_ctrl_adc_drv_gpio_channel_map.h"

/* ###### Private defines ###### */
#define VOL_CTRL_ADC_DRV_BITWIDTH    ADC_WIDTH_BIT_12
#define VOL_CTRL_ADC_DRV_ATTEN       ADC_ATTEN_DB_12
#define VOL_CTRL_ADC_DRV_MAX_READING 4095.0f

/* ###### Private variables ###### */
static vol_ctrl_adc_drv_t* vol_ctrl_adc_instance = NULL;

/* ###### Public function implementation ###### */
int vol_ctrl_adc_drv_open(vol_ctrl_adc_drv_t*              dev,
                          const vol_ctrl_adc_drv_config_t* cfg)
{
    if (dev == NULL || cfg == NULL)
    {
        return VOL_CTRL_ADC_DRV_ERROR;
    }

    if (dev->initialized == true)
    {
        BASE_LOG(cfg->log, BASE_LOG_WARN, "Volume control already initialized");
        return VOL_CTRL_ADC_DRV_OK;
    }

    if (vol_ctrl_adc_instance != NULL)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "open: Volume control driver already active");
        return VOL_CTRL_ADC_DRV_ERROR;
    }

    adc1_channel_t adc_channel = ADC1_CHANNEL_0;
    if (vol_ctrl_adc_gpio_to_channel(cfg->gpio_pin, &adc_channel) != 0)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "open: GPIO pin %d is not ADC-capable", cfg->gpio_pin);
        return VOL_CTRL_ADC_DRV_ERROR;
    }

    if (adc1_config_width(VOL_CTRL_ADC_DRV_BITWIDTH) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "open: Failed configuring ADC width");

        return VOL_CTRL_ADC_DRV_ERROR;
    }

    if (adc1_config_channel_atten(adc_channel, VOL_CTRL_ADC_DRV_ATTEN) !=
        ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "open: Failed configuring ADC channel for GPIO pin %d",
                 cfg->gpio_pin);

        return VOL_CTRL_ADC_DRV_ERROR;
    }

    dev->gpio_pin    = cfg->gpio_pin;
    dev->channel     = adc_channel;
    dev->log         = cfg->log;
    dev->initialized = true;

    vol_ctrl_adc_instance = dev;

    BASE_LOG(cfg->log, BASE_LOG_INFO,
             "open: GPIO pin %d initialized (ADC1 channel=%d)", cfg->gpio_pin,
             adc_channel);

    return VOL_CTRL_ADC_DRV_OK;
}

int vol_ctrl_adc_drv_close(vol_ctrl_adc_drv_t* dev)
{
    if (dev == NULL || dev->initialized == false)
    {
        return VOL_CTRL_ADC_DRV_ERROR;
    }

    if (vol_ctrl_adc_instance != dev)
    {
        return VOL_CTRL_ADC_DRV_ERROR;
    }

    gpio_reset_pin(dev->gpio_pin);

    dev->initialized      = false;
    vol_ctrl_adc_instance = NULL;

    BASE_LOG(dev->log, BASE_LOG_INFO, "close: GPIO pin %d closed",
             dev->gpio_pin);

    return VOL_CTRL_ADC_DRV_OK;
}

float vol_ctrl_adc_drv_read_level(const vol_ctrl_adc_drv_t* dev)
{
    if (dev == NULL || dev->initialized == false)
    {
        return 0.0f;
    }

    int raw_value = 0;
    raw_value     = adc1_get_raw(dev->channel);

    if (raw_value < 0)
    {
        BASE_LOG(dev->log, BASE_LOG_DEBUG,
                 "read: Failed reading ADC value on GPIO pin %d",
                 dev->gpio_pin);
        return 0.0f;
    }

    float level = (float)raw_value / VOL_CTRL_ADC_DRV_MAX_READING;

    if (level > 1.0f)
    {
        level = 1.0f;
    }

    return level;
}
