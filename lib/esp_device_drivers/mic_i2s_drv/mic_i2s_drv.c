
/** @file mic_i2s_drv.c
 *
 * @brief Implementation of I2S MEMS microphone driver.
 *
 * Handles I2S communication with MEMS microphones (ICS43434, INMP441, etc.),
 * including sample format conversion (24-bit to 16-bit), configurable gain,
 * and noise gating.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "mic_i2s_drv.h"
//
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
//
#include <driver/i2s.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

/* ###### Private defines ###### */
#define MIC_I2S_DRV_DMA_BUF_LEN    256 // DMA buffer size in samples
#define MIC_I2S_DRV_SAMPLE_LEN_256 256 // Application read size in samples

/*
 * Bounded read timeout to avoid stalling the whole system if I2S stops.
 * At 16 kHz, 256 samples take 16 ms; at 48 kHz, 256 samples take ~5.33 ms.
 */
#define MIC_I2S_DRV_I2S_READ_TIMEOUT_MS 20

/* ###### Private variables ###### */
static const int MIC_I2S_DRV_NOISE_THRESHOLD =
    0; // According to a signed 16 bit value.

/* ###### Private functions ###### */

/* ###### Public function implementation ###### */
int mic_i2s_drv_open(mic_i2s_drv_t* dev, const mic_i2s_drv_config_t* cfg)
{
    if (dev == NULL || cfg == NULL)
    {
        return MIC_I2S_DRV_ERROR;
    }

    /* Prevent double initialization */
    if (dev->initialized == true)
    {
        BASE_LOG(cfg->log, BASE_LOG_WARN,
                 "I2S microphone already initialized.");
        return MIC_I2S_DRV_OK;
    }

    /* Validate configuration parameters */
    if (cfg->gain_shift < MIC_I2S_DRV_MIN_GAIN_SHIFT ||
        cfg->gain_shift > MIC_I2S_DRV_MAX_GAIN_SHIFT)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR, "invalid gain shift.");

        return MIC_I2S_DRV_ERROR;
    }

    if (cfg->sample_rate <= 0)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR, "invalid sample rate.");

        return MIC_I2S_DRV_ERROR;
    }

    /* Configure microphone and I2S settings. */
    i2s_mode_t i2s_mode = (I2S_MODE_MASTER | I2S_MODE_RX);

    const i2s_config_t mic_config = {
        .mode            = i2s_mode,
        .sample_rate     = cfg->sample_rate,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
        .channel_format =
            I2S_CHANNEL_FMT_ONLY_LEFT, // Note: on some older ESP32 I2S RX
                                       // setups this appeared swapped
                                       // (ONLY_RIGHT yielded LEFT). ESP32-S3
                                       // behaves "as expected" (LEFT is LEFT).
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count        = 3,
        /* I2S Hardware -> [Buffer 1] -> [Buffer 2] -> [Buffer 3] -> Application
                            Filling       Ready         Reading */
        .dma_buf_len        = MIC_I2S_DRV_DMA_BUF_LEN,
        .use_apll           = true,
        .tx_desc_auto_clear = false,
        .fixed_mclk         = 0};

    const i2s_pin_config_t mic_pins = {.bck_io_num   = cfg->bck_pin,
                                       .ws_io_num    = cfg->ws_pin,
                                       .data_out_num = I2S_PIN_NO_CHANGE,
                                       .data_in_num  = cfg->data_in_pin};

    BASE_LOG(cfg->log, BASE_LOG_DEBUG,
             "Attempting to install I2S driver on port %d.", cfg->port);
    if (i2s_driver_install(cfg->port, &mic_config, 0, NULL) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR, "Failed installing I2S on port %d.",
                 cfg->port);

        return MIC_I2S_DRV_ERROR;
    }

    BASE_LOG(cfg->log, BASE_LOG_DEBUG,
             "Attempting to set I2S pins (BCK:%d WS:%d DIN:%d).", cfg->bck_pin,
             cfg->ws_pin, cfg->data_in_pin);
    if (i2s_set_pin(cfg->port, &mic_pins) != ESP_OK)
    {
        i2s_driver_uninstall(cfg->port); // Cleanup on failure

        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed setting I2S pins (BCK:%d WS:%d DIN:%d).", cfg->bck_pin,
                 cfg->ws_pin, cfg->data_in_pin);

        return MIC_I2S_DRV_ERROR;
    }

    BASE_LOG(cfg->log, BASE_LOG_DEBUG, "Attempting to zero I2S DMA buffer.");
    if (i2s_zero_dma_buffer(cfg->port) != ESP_OK)
    {
        i2s_driver_uninstall(cfg->port); // Cleanup on failure

        BASE_LOG(cfg->log, BASE_LOG_ERROR, "Failed zeroing I2S DMA buffer.");

        return MIC_I2S_DRV_ERROR;
    }

    /* Init complete: Copy fields from config to driver handle. */
    dev->port        = cfg->port;
    dev->gain_shift  = cfg->gain_shift;
    dev->log         = cfg->log;
    dev->initialized = true;

    BASE_LOG(cfg->log, BASE_LOG_INFO, "open: sr=%d gain=%d", cfg->sample_rate,
             cfg->gain_shift);

    return MIC_I2S_DRV_OK;
}

int mic_i2s_drv_read_256(const mic_i2s_drv_t* dev, int16_t* mic_buffer)
{
    /* Parameter validation */
    if (dev == NULL || mic_buffer == NULL)
    {
        return MIC_I2S_DRV_ERROR; // Early return for invalid parameters, don't
                                  // log to avoid spam.
    }

    /* Read 24 bit sample via I2S and DMA. */
    int32_t raw_buffer[MIC_I2S_DRV_SAMPLE_LEN_256];
    size_t  bytes_read = 0;

    esp_err_t result =
        i2s_read(dev->port, (void*)raw_buffer, sizeof(raw_buffer), &bytes_read,
                 pdMS_TO_TICKS(MIC_I2S_DRV_I2S_READ_TIMEOUT_MS));

    /* On timeout/partial availability, i2s_read may return fewer bytes. */
    if (result != ESP_OK)
    {
        if (result != ESP_ERR_TIMEOUT)
        {
            return MIC_I2S_DRV_ERROR; // Don't log to avoid spam.
        }
    }

    /* Defensive: must be sample-aligned (32-bit words). */
    if ((bytes_read % sizeof(int32_t)) != 0)
    {
        return MIC_I2S_DRV_ERROR;
    }

    const size_t samples_read = bytes_read / sizeof(int32_t);
    for (size_t i = samples_read; i < (size_t)MIC_I2S_DRV_SAMPLE_LEN_256; i++)
    {
        raw_buffer[i] = 0;
    }

    /*
        Downscale 24 bit sample to 16 bit sample, this is decent enough audio
       quality. NOTE: The I2S communication needs a 32 bit buffer, even though
       only 24 bits of it are used.
    */
    for (int i = 0; i < MIC_I2S_DRV_SAMPLE_LEN_256; i++)
    {
        /* 32 bit > 24 bit. */
        int32_t sample = raw_buffer[i] >> 8;

        if ((sample & 0x00800000) != 0) // two-complements sign extention
        {
            sample |= 0xFF000000;
        }
        else
        {
            sample &= 0x00FFFFFF;
        }

        /* 24 bit > 16bit with software gain and saturation protection. */
        int32_t amplified_sample =
            sample >> dev->gain_shift; // Configurable gain boost

        /* Apply saturation to prevent overflow/underflow for signed 16-bit */
        if (amplified_sample > 32767)
        {
            amplified_sample = 32767;
        }
        else if (amplified_sample < -32768)
        {
            amplified_sample = -32768;
        }

        int16_t final_sample = (int16_t)amplified_sample;

        /* Apply noise threshold to avoid echoes. */
        if (abs(final_sample) > MIC_I2S_DRV_NOISE_THRESHOLD)
        {
            mic_buffer[i] = final_sample;
        }
        else
        {
            mic_buffer[i] = 0;
        }
    }

    return MIC_I2S_DRV_OK;
}

int mic_i2s_drv_clear_dma_buffer(const mic_i2s_drv_t* dev)
{
    if (dev == NULL)
    {
        return MIC_I2S_DRV_ERROR;
    }

    if (i2s_zero_dma_buffer(dev->port) != ESP_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR,
                 "Failed clearing DMA buffer on port %d", dev->port);

        return MIC_I2S_DRV_ERROR;
    }

    BASE_LOG(dev->log, BASE_LOG_DEBUG, "DMA buffer cleared");

    return MIC_I2S_DRV_OK;
}

int mic_i2s_drv_close(mic_i2s_drv_t* dev)
{
    if (dev == NULL)
    {
        return MIC_I2S_DRV_ERROR;
    }

    if (i2s_zero_dma_buffer(dev->port) != ESP_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR,
                 "Failed zeroing I2S DMA buffer on port %d", dev->port);

        return MIC_I2S_DRV_ERROR;
    }

    if (i2s_driver_uninstall(dev->port) != ESP_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR, "Failed uninstalling I2S on port %d",
                 dev->port);

        return MIC_I2S_DRV_ERROR;
    }

    dev->initialized = false;

    BASE_LOG(dev->log, BASE_LOG_INFO, "closed");

    return MIC_I2S_DRV_OK;
}

/* ###### Private functions implementation ###### */
