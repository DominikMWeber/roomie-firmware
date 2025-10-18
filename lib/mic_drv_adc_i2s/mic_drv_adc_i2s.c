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
#define MIC_DRV_ADC_I2S_DC_OFFSET_1_25V 1420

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
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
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
    if (!dev || !mic_buffer)
        return;

    uint8_t dma_bytes[MIC_DRV_ADC_I2S_SAMPLE_LEN_256 * 2];
    size_t bytes_read = 0;

    // Liest 256 Samples (512 Bytes) aus dem I2S DMA-Buffer
    i2s_read(dev->port, dma_bytes, sizeof(dma_bytes), &bytes_read, portMAX_DELAY);

    // --- DC-Tracking (langsamer Lowpass) ---
    static float dc_offset = 1500.0f; // Startwert: ~1.25V Bias bei 12-bit (≈1420–1700)
    const float beta = 0.001f;        // DC-Tracking Geschwindigkeit (kleiner = langsamer)

    // --- Hochpass-Filter (1. Ordnung) gegen Rest-DC und "Badezimmer" ---
    static float y_prev = 0.0f, x_prev = 0.0f;
    const float alpha = 0.985f; // ≈200 Hz Cutoff bei 8 kHz Sampling

    for (int i = 0; i < MIC_DRV_ADC_I2S_SAMPLE_LEN_256; i++)
    {
        // 1. 16-Bit-Wort im DMA-Puffer (Little-Endian zusammenbauen)
        uint16_t sample16 = (uint16_t)dma_bytes[2 * i] | ((uint16_t)dma_bytes[2 * i + 1] << 8);

        // 2. 12-Bit-ADC-Wert extrahieren (linksjustiert → rechtsjustiert)
        uint16_t adc12 = sample16 >> 4; // gültig: Bits [15:4]

        // 3. In signed konvertieren (um 0 herum zentrieren)
        //    DC-Offset dynamisch verfolgen und abziehen
        dc_offset = (1.0f - beta) * dc_offset + beta * adc12;
        float centered = (float)adc12 - dc_offset;

        // 4. Leichter Hochpass (entfernt Rest-DC + tiefe Resonanzen)
        float y = alpha * (y_prev + centered - x_prev);
        x_prev = centered;
        y_prev = y;

        // 5. 12-bit → 16-bit skalieren und etwas absenken, um Clipping zu vermeiden
        int32_t sample16_out = (int32_t)(y * 16.0f); // (<<4)
        sample16_out /= 2;                           // leichte Lautstärkereduktion

        // 6. In Ausgabepuffer schreiben
        mic_buffer[i] = (int16_t)sample16_out;
    }
}

int mic_drv_adc_i2s_clear_dma_buffer(const mic_drv_adc_i2s_t *dev)
{
    if (dev == NULL)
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
