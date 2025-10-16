/* ###### Includes ###### */
#include "mic_drv_adc_i2s.h"
//
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <math.h>
//
#include <driver/i2s.h>
#include <driver/adc.h>
#include <esp_adc_cal.h>

/* ###### Private defines ###### */
#define MIC_DRV_ADC_I2S_DMA_BUF_LEN 256
#define MIC_DRV_ADC_I2S_SAMPLE_LEN_256 256
#define MIC_DRV_ADC_I2S_NOISE_THRESHOLD 20 // Optional: suppress very small signals
#define MIC_DRV_ADC_I2S_DC_OFFSET_1_25V 1420 // 

/* ###### Private variables ###### */

/* ###### Private functions ###### */

/* ###### Public function implementation ###### */

int mic_drv_adc_i2s_open(mic_drv_adc_i2s_t *dev, const mic_drv_adc_i2s_config_t *cfg)
{
    if (dev == NULL || cfg == NULL)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    /* Copy configuration to driver handle */
    dev->port = cfg->port;
    dev->adc_unit = cfg->adc_unit;
    dev->channel = cfg->channel;

    /* Configure ADC unit and channel */
    if (cfg->adc_unit == ADC_UNIT_1)
    {
        adc1_config_width(ADC_WIDTH_BIT_12);
        adc1_config_channel_atten(cfg->channel, ADC_ATTEN_DB_12); // 0-3.6V input range
    }
    else
    {
        // ADC2 not recommended with Wi-Fi, but kept for compatibility
        return MIC_DRV_ADC_I2S_ERROR;
    }

    /* Configure I2S for ADC mode */
    const i2s_config_t i2s_config = {
        .mode = I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_ADC_BUILT_IN,
        .sample_rate = cfg->sample_rate,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_RIGHT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 4,
        .dma_buf_len = MIC_DRV_ADC_I2S_DMA_BUF_LEN,
        .use_apll = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0};

    if (i2s_driver_install(cfg->port, &i2s_config, 0, NULL) != ESP_OK)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    if (i2s_set_adc_mode(cfg->adc_unit, cfg->channel) != ESP_OK)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    if (i2s_adc_enable(cfg->port) != ESP_OK)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    return MIC_DRV_ADC_I2S_OK;
}

void mic_drv_adc_i2s_read_256(const mic_drv_adc_i2s_t *dev, int16_t *mic_buffer)
{
    if (dev == NULL || mic_buffer == NULL)
    {
        return;
    }

    size_t bytes_read = 0;
    uint16_t raw_buffer[MIC_DRV_ADC_I2S_SAMPLE_LEN_256];

    /* Read raw ADC samples from I2S DMA */
    i2s_read(dev->port, (void *)raw_buffer, sizeof(raw_buffer), &bytes_read, portMAX_DELAY);

    /* Convert 12-bit unsigned ADC samples to signed 16-bit centered values */
    // TODO: This is shitty, use highpass instead
    for (int i = 0; i < MIC_DRV_ADC_I2S_SAMPLE_LEN_256; i++)
    {
        int32_t sample = (int32_t)(raw_buffer[i] & 0x0FFF); // Mask 12-bit value
        sample -= MIC_DRV_ADC_I2S_DC_OFFSET_1_25V;          // Center around zero
        sample <<= 4;                                       // Upscale to 16-bit range

        /* Optional: Apply noise threshold */
        if (abs(sample) < MIC_DRV_ADC_I2S_NOISE_THRESHOLD)
        {
            sample = 0;
        }

        mic_buffer[i] = (int16_t)sample;
    }
}

int mic_drv_adc_i2s_close(const mic_drv_adc_i2s_t *dev)
{
    if (dev == NULL)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    if (i2s_adc_disable(dev->port) != ESP_OK)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    if (i2s_driver_uninstall(dev->port) != ESP_OK)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    return MIC_DRV_ADC_I2S_OK;
}

/* ###### Private functions implementation ###### */
