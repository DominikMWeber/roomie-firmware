/* ###### Includes ###### */
#include "mic_drv_adc_i2s.h"
//
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
//
#include <driver/i2s.h>
#include <driver/adc.h>
#include <esp_adc_cal.h>

/* ###### Private defines ###### */
#define MIC_DRV_ADC_I2S_DMA_BUF_LEN 64 // Smaller for reduced jitter
#define MIC_DRV_ADC_I2S_SAMPLE_LEN_256 256

/* ###### Private variables ###### */

/* ###### Private functions ###### */

/* ###### Public function implementation ###### */

int mic_drv_adc_i2s_open(mic_drv_adc_i2s_t *dev, const mic_drv_adc_i2s_config_t *cfg)
{
    if (!dev || !cfg)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    /* Validate configuration parameters */
    if (cfg->sample_rate <= 0 || cfg->sample_rate > 192000)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    if (cfg->port != I2S_NUM_0 && cfg->port != I2S_NUM_1)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    if (cfg->dc_bias_voltage < 0.0f || cfg->dc_bias_voltage > 3.6f)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    /* Copy configuration to driver handle */
    dev->port = cfg->port;
    dev->adc_unit = cfg->adc_unit;
    dev->channel = cfg->channel;

    /* Calculate DC offset in ADC counts from bias voltage
     * For 12-bit ADC with ADC_ATTEN_DB_12 (0-3.6V range):
     * ADC counts = (voltage / 3.6V) * 4096 */
    const float adc_max_voltage = 3.6f;   // ADC_ATTEN_DB_12 max voltage
    const uint16_t adc_max_counts = 4096; // 12-bit ADC
    dev->dc_offset = (uint16_t)(cfg->dc_bias_voltage * adc_max_counts / adc_max_voltage);

    /* Configure ADC unit and channel */
    if (cfg->adc_unit == ADC_UNIT_1)
    {
        adc1_config_width(ADC_WIDTH_BIT_12);

        // NOTE: Change DC offset calculation if attenuation changes!
        adc1_config_channel_atten(cfg->channel, ADC_ATTEN_DB_12); // 0-3.6V input range
    }
    else
    {
        // ADC2 not recommended with Wi-Fi, but kept for compatibility
        return MIC_DRV_ADC_I2S_ERROR;
    }

    /* Configure I2S for ADC mode - optimized for reduced jitter */
    const i2s_config_t i2s_config = {
        .mode = I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_ADC_BUILT_IN,
        .sample_rate = cfg->sample_rate,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1, // Higher priority interrupt
        .dma_buf_count = 8,                       // More buffers to reduce timing sensitivity
        .dma_buf_len = 64,                        // Smaller buffers for lower latency/jitter
        .use_apll = true,                         // Use APLL for more stable clock
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0};

    if (i2s_driver_install(cfg->port, &i2s_config, 0, NULL) != ESP_OK)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    if (i2s_set_adc_mode(cfg->adc_unit, cfg->channel) != ESP_OK)
    {
        i2s_driver_uninstall(cfg->port);
        return MIC_DRV_ADC_I2S_ERROR;
    }

    /* Set clock again, since sample rate configuration above might not be implemented with Arduino framework (possible bug!). */
    if (i2s_set_clk(cfg->port,
                    cfg->sample_rate,
                    I2S_BITS_PER_SAMPLE_16BIT,
                    I2S_CHANNEL_MONO) != ESP_OK)
    {
        i2s_driver_uninstall(cfg->port);
        return MIC_DRV_ADC_I2S_ERROR;
    }

    if (i2s_adc_enable(cfg->port) != ESP_OK)
    {
        i2s_driver_uninstall(cfg->port);
        return MIC_DRV_ADC_I2S_ERROR;
    }

    return MIC_DRV_ADC_I2S_OK;
}

void mic_drv_adc_i2s_read_256(const mic_drv_adc_i2s_t *dev, int16_t *mic_buffer)
{
    if (!dev || !mic_buffer)
    {
        return;
    }

    uint8_t dma_bytes[MIC_DRV_ADC_I2S_SAMPLE_LEN_256 * 2];
    size_t bytes_read = 0;

    // Read 256 samples (512 bytes) from I2S DMA buffer
    i2s_read(dev->port, dma_bytes, sizeof(dma_bytes), &bytes_read, portMAX_DELAY);

    for (int i = 0; i < MIC_DRV_ADC_I2S_SAMPLE_LEN_256; i++)
    {
        int16_t no_offset_sample = 0;
        int16_t scaled_sample = 0;
        uint16_t adc_sample_16 = (uint16_t)dma_bytes[2 * i] |           // LSB
                                 ((uint16_t)dma_bytes[2 * i + 1] << 8); // MSB

        adc_sample_16 = adc_sample_16 & 0x0FFF;                                // Mask to 12 bits from ADC
        no_offset_sample = ((int16_t)adc_sample_16) - (int16_t)dev->dc_offset; // Remove DC offset.

        scaled_sample = no_offset_sample << 4; // Scale 12 bit to 16 bit.

        mic_buffer[i] = scaled_sample;
    }
}

int mic_drv_adc_i2s_clear_dma_buffer(const mic_drv_adc_i2s_t *dev)
{
    if (!dev)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    if (i2s_zero_dma_buffer(dev->port) != ESP_OK)
    {
        return MIC_DRV_ADC_I2S_ERROR;
    }

    return MIC_DRV_ADC_I2S_OK;
}

int mic_drv_adc_i2s_close(const mic_drv_adc_i2s_t *dev)
{
    if (!dev)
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
