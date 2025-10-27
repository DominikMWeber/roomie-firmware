
/* ###### Includes ###### */
#include "spk_drv.h"
//
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
//
#include <driver/i2s.h>

/* ###### Private defines ###### */
#define SPK_DRV_DMA_BUF_LEN 256
#define SPK_DRV_SAMPLE_LEN_256 256
#define SPK_DRV_SAMPLE_LEN_512 512

// TODO: +++ Implement gain adjustment of speaker (connect to HW potentiometer if possible)

/* ###### Private variables ###### */

/* ###### Private functions ###### */

/* ###### Public function implementation ###### */
int spk_drv_open(spk_drv_t *dev, const spk_drv_config_t *cfg)
{
    if (!dev || !cfg)
    {
        return SPK_DRV_ERROR;
    }

    /* Validate configuration parameters */
    if (cfg->sample_rate <= 0 || cfg->sample_rate > 192000)
    {
        return SPK_DRV_ERROR;
    }

    if (cfg->port != I2S_NUM_0 && cfg->port != I2S_NUM_1)
    {
        return SPK_DRV_ERROR;
    }

    /* Copy fields from config to driver handle. */
    dev->port = cfg->port;

    /* Configure speaker and I2S settings. */
    i2s_mode_t i2s_mode = (I2S_MODE_MASTER | I2S_MODE_TX);

    const i2s_config_t spk_config = {
        .mode = i2s_mode,
        .sample_rate = cfg->sample_rate,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT, // TODO: + Make configurable (left, right, stereo) --- TODO: +++ Make configurable (left, right, stereo)
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 3,
        .dma_buf_len = SPK_DRV_DMA_BUF_LEN,
        .use_apll = false, // TODO: +++ Consider APLL with speaker for better clock accuracy (and better audio quality?)
        .tx_desc_auto_clear = true,
        .fixed_mclk = 0};

    const i2s_pin_config_t spk_pins = {
        .bck_io_num = cfg->bck_pin,
        .ws_io_num = cfg->ws_pin,
        .data_out_num = cfg->data_out_pin,
        .data_in_num = I2S_PIN_NO_CHANGE};

    if (i2s_driver_install(cfg->port, &spk_config, 0, NULL) != ESP_OK)
    {
        return SPK_DRV_ERROR;
    }

    if (i2s_set_pin(cfg->port, &spk_pins) != ESP_OK)
    {
        i2s_driver_uninstall(cfg->port);
        return SPK_DRV_ERROR;
    }

    if (i2s_zero_dma_buffer(cfg->port) != ESP_OK)
    {
        i2s_driver_uninstall(cfg->port);
        return SPK_DRV_ERROR;
    }

    return SPK_DRV_OK;
}

void spk_drv_write_256_to_512(const spk_drv_t *dev, const int16_t *spk_buffer)
{
    if (!dev || !spk_buffer)
    {
        return;
    }

    static int16_t extended_spk_buffer[SPK_DRV_SAMPLE_LEN_512];
    size_t bytes_written;

    for (int i = 0; i < SPK_DRV_SAMPLE_LEN_256; ++i)
    {
        extended_spk_buffer[2 * i] = spk_buffer[i];     // Left
        extended_spk_buffer[2 * i + 1] = spk_buffer[i]; // Right
    }

    i2s_write(dev->port, (void *)extended_spk_buffer, sizeof(extended_spk_buffer), &bytes_written, portMAX_DELAY);
}

void spk_drv_write_256(const spk_drv_t *dev, const int16_t *spk_buffer)
{
    if (!dev || !spk_buffer)
    {
        return;
    }

    size_t bytes_written;

    i2s_write(dev->port, (void *)spk_buffer, sizeof(int16_t) * SPK_DRV_SAMPLE_LEN_256, &bytes_written, portMAX_DELAY);
}

int spk_drv_clear_dma_buffer(const spk_drv_t *dev)
{
    if (!dev)
    {
        return SPK_DRV_ERROR;
    }

    if (i2s_zero_dma_buffer(dev->port) != ESP_OK)
    {
        return SPK_DRV_ERROR;
    }

    return SPK_DRV_OK;
}

int spk_drv_close(spk_drv_t *dev)
{
    if (!dev)
    {
        return SPK_DRV_ERROR;
    }

    if (i2s_zero_dma_buffer(dev->port) != ESP_OK)
    {
        return SPK_DRV_ERROR;
    }

    if (i2s_driver_uninstall(dev->port) != ESP_OK)
    {
        return SPK_DRV_ERROR;
    }

    return SPK_DRV_OK;
}

/* ###### Private functions implementation ###### */