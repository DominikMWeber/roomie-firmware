
/* ###### Includes ###### */
#include "mic_drv.h"
#include "error_handling.h"
//
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
//
#include <driver/i2s.h>

/* ###### Private defines ###### */
#define MIC_DRV_DMA_BUF_LEN 1024
#define MIC_DRV_SAMPLE_LEN_256 256

/* ###### Private variables ###### */
const int MIC_DRV_NOISE_THRESHOLD = 100; // According to a signed 16 bit value.

/* ###### Private functions ###### */

/* ###### Public function implementation ###### */
int mic_drv_open(mic_drv_t *dev, const mic_drv_config_t *config)
{
    // TODO: HAL driver modules should not rely on error handling modules. This should only be used on the application layer.
    CHECK_NULL(dev);
    CHECK_NULL(config);

    /* Copy fields from config to driver handle. */
    dev->port = config->port;

    /* Configure microhpone and I2S settings. */
    i2s_mode_t i2s_mode = (I2S_MODE_MASTER | I2S_MODE_RX);

    const i2s_config_t mic_config = {
        .mode = i2s_mode,
        .sample_rate = config->sample_rate,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_RIGHT, // NOTE: RIGHT is actually LEFT (it's a bug!).
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = MIC_DRV_DMA_BUF_LEN, // TODO: Double-check this.
        .use_apll = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0};

    const i2s_pin_config_t mic_pins = {
        .bck_io_num = config->bck_pin,
        .ws_io_num = config->ws_pin,
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num = config->data_in_pin};

    esp_err_t err = i2s_driver_install(config->port, &mic_config, 0, NULL);
    CHECK_ERROR(err, MIC_DRV_ERROR);

    err = i2s_set_pin(config->port, &mic_pins);
    CHECK_ERROR(err, MIC_DRV_ERROR);

    err = i2s_zero_dma_buffer(config->port);
    CHECK_ERROR(err, MIC_DRV_ERROR);

    return MIC_DRV_OK;
}

void mic_drv_read_256(const mic_drv_t *dev, int16_t *mic_buffer)
{
    /* Read 24 bit sample via I2S and DMA. */
    static int32_t raw_buffer[MIC_DRV_SAMPLE_LEN_256];
    size_t bytes_read;

    i2s_read(dev->port, (void *)raw_buffer, sizeof(raw_buffer), &bytes_read, portMAX_DELAY);

    /*
        Downscale 24 bit sample to 16 bit sample, this is decent enough audio quality.
        NOTE: The I2S communication needs a 32 bit buffer, even though only 24 bits of it are used.
    */
    for (int i = 0; i < MIC_DRV_SAMPLE_LEN_256; i++)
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

        /* 24 bit > 16bit. */
        int16_t final_sample = sample >> 8;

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

int mic_drv_close(const mic_drv_t *dev)
{
    CHECK_NULL(dev);

    esp_err_t err = i2s_zero_dma_buffer(dev->port);
    CHECK_ERROR(err, MIC_DRV_ERROR);

    err = i2s_driver_uninstall(dev->port);
    CHECK_ERROR(err, MIC_DRV_ERROR);

    return MIC_DRV_OK;
}

/* ###### Private functions implementation ###### */