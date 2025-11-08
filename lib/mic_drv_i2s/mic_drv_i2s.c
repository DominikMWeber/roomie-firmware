
/* ###### Includes ###### */
#include "mic_drv_i2s.h"
//
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
//
#include <driver/i2s.h>

/* ###### Private defines ###### */
#define MIC_DRV_I2S_DMA_BUF_LEN 256
#define MIC_DRV_I2S_SAMPLE_LEN_256 256

/* ###### Private variables ###### */
static const int MIC_DRV_NOISE_THRESHOLD = 100; // According to a signed 16 bit value.

/* ###### Private functions ###### */

/* ###### Public function implementation ###### */
int mic_drv_i2s_open(mic_drv_i2s_t *dev, const mic_drv_i2s_config_t *cfg)
{
    if (!dev || !cfg)
    {
        return MIC_DRV_I2S_ERROR;
    }

    /* Copy fields from config to driver handle. */
    dev->port = cfg->port;
    dev->gain_shift = cfg->gain_shift;

    /* Configure microhpone and I2S settings. */
    i2s_mode_t i2s_mode = (I2S_MODE_MASTER | I2S_MODE_RX);

    const i2s_config_t mic_config = {
        .mode = i2s_mode,
        .sample_rate = cfg->sample_rate,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_RIGHT, // NOTE: RIGHT is actually LEFT (it's a bug!).
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 3,
        .dma_buf_len = MIC_DRV_I2S_DMA_BUF_LEN, // TODO: Double-check this.
        .use_apll = true,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0};

    const i2s_pin_config_t mic_pins = {
        .bck_io_num = cfg->bck_pin,
        .ws_io_num = cfg->ws_pin,
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num = cfg->data_in_pin};

    if (i2s_driver_install(cfg->port, &mic_config, 0, NULL) != 0)
    {
        return MIC_DRV_I2S_ERROR;
    }

    if (i2s_set_pin(cfg->port, &mic_pins) != 0)
    {
        return MIC_DRV_I2S_ERROR;
    }

    if (i2s_zero_dma_buffer(cfg->port) != 0)
    {
        return MIC_DRV_I2S_ERROR;
    }

    return MIC_DRV_I2S_OK;
}

void mic_drv_i2s_read_256(const mic_drv_i2s_t *dev, int16_t *mic_buffer)
{
    /* Read 24 bit sample via I2S and DMA. */
    static int32_t raw_buffer[MIC_DRV_I2S_SAMPLE_LEN_256];
    size_t bytes_read;

    i2s_read(dev->port, (void *)raw_buffer, sizeof(raw_buffer), &bytes_read, portMAX_DELAY);

    /*
        Downscale 24 bit sample to 16 bit sample, this is decent enough audio quality.
        NOTE: The I2S communication needs a 32 bit buffer, even though only 24 bits of it are used.
    */
    for (int i = 0; i < MIC_DRV_I2S_SAMPLE_LEN_256; i++)
    {
        /* 32 bit > 24 bit. */
        int32_t sample = raw_buffer[i] >> 8;

        if (sample & 0x00800000) // correct two-complements sign extention
        {
            sample |= 0xFF000000;
        }
        else
        {
            sample &= 0x00FFFFFF;
        }

        /* 24 bit > 16bit with software gain and saturation protection. */
        int32_t amplified_sample = sample >> dev->gain_shift; // Configurable gain boost

        /* Apply saturation to prevent overflow/underflow for signed 16-bit */
        if (amplified_sample > 32767)
        {
            amplified_sample = 32767; // Max positive value for int16_t
        }
        else if (amplified_sample < -32768)
        {
            amplified_sample = -32768; // Max negative value for int16_t
        }

        int16_t final_sample = (int16_t)amplified_sample;

        /* Apply noise threshold to avoid echoes. */
        if (abs(final_sample) > MIC_DRV_NOISE_THRESHOLD)
        {
            mic_buffer[i] = final_sample;
        }
        else
        {
            mic_buffer[i] = 0;
        }
    }
}

int mic_drv_i2s_clear_dma_buffer(const mic_drv_i2s_t *dev)
{
    if (!dev)
    {
        return MIC_DRV_I2S_ERROR;
    }

    if (i2s_zero_dma_buffer(dev->port) != 0)
    {
        return MIC_DRV_I2S_ERROR;
    }

    return MIC_DRV_I2S_OK;
}

int mic_drv_i2s_close(const mic_drv_i2s_t *dev)
{
    if (!dev)
    {
        return MIC_DRV_I2S_ERROR;
    }

    if (i2s_zero_dma_buffer(dev->port) != 0)
    {
        return MIC_DRV_I2S_ERROR;
    }

    if (i2s_driver_uninstall(dev->port) != 0)
    {
        return MIC_DRV_I2S_ERROR;
    }

    return MIC_DRV_I2S_OK;
}

/* ###### Private functions implementation ###### */