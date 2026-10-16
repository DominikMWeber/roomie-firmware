/* ###### Includes ###### */
#include "pcm1808_drv.h"
//
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
//
#include <driver/gpio.h>
#include <driver/i2s.h>
//
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

/* ###### Private defines ###### */
#define PCM1808_DRV_DMA_BUF_LEN 256 // DMA buffer size in samples
/*
 * Bounded read timeout to avoid stalling the whole system if I2S stops.
 * At 48 kHz, 256 samples take ~5.33 ms, so 20 ms provides ample slack.
 */
#define PCM1808_DRV_I2S_READ_TIMEOUT_MS 20

/* ###### Private variables ###### */
static const int PCM1808_DRV_NOISE_THRESHOLD =
    0; // According to a signed 16 bit value.

/* ###### Private functions ###### */
static int pcm1808_drv_configure_ctrl_pins_(const pcm1808_drv_config_t* cfg);
static int pcm1808_drv_configure_i2s_(const pcm1808_drv_config_t* cfg);

/* ###### Public function implementation ###### */
int pcm1808_drv_open(pcm1808_drv_t* dev, const pcm1808_drv_config_t* cfg)
{
    if (dev == NULL || cfg == NULL)
    {
        return PCM1808_DRV_ERROR;
    }

    if (dev->initialized == true)
    {
        BASE_LOG(cfg->log, BASE_LOG_WARN, "I2S ADC already initialized");
        return PCM1808_DRV_OK;
    }

    if (cfg->gain_shift < PCM1808_DRV_MIN_GAIN_SHIFT ||
        cfg->gain_shift > PCM1808_DRV_MAX_GAIN_SHIFT)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR, "invalid gain shift");
        return PCM1808_DRV_ERROR;
    }

    if (cfg->sample_rate <= 0)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR, "invalid sample rate");
        return PCM1808_DRV_ERROR;
    }

    if (cfg->sample_rate != 48000)
    {
        BASE_LOG(cfg->log, BASE_LOG_WARN,
                 "firmware audio pipeline expects 48kHz mic input (got %d)",
                 cfg->sample_rate);
    }

    /* Optional: configure FMT/MD0/MD1 via GPIO (skipped when hardwired) */
    if (cfg->configure_ctrl_pins == true)
    {
        if (pcm1808_drv_configure_ctrl_pins_(cfg) != PCM1808_DRV_OK)
        {
            BASE_LOG(cfg->log, BASE_LOG_ERROR,
                     "Failed configuring control pins (FMT/MD0/MD1)");

            return PCM1808_DRV_ERROR;
        }
    }
    else
    {
        BASE_LOG(cfg->log, BASE_LOG_INFO,
                 "control pins hardwired: skipping GPIO strap config");
    }

    if (pcm1808_drv_configure_i2s_(cfg) != PCM1808_DRV_OK)
    {
        return PCM1808_DRV_ERROR;
    }

    dev->port        = cfg->port;
    dev->gain_shift  = cfg->gain_shift;
    dev->log         = cfg->log;
    dev->initialized = true;

    BASE_LOG(cfg->log, BASE_LOG_INFO, "open: sr=%d gain=%d", cfg->sample_rate,
             cfg->gain_shift);

    return PCM1808_DRV_OK;
}

int pcm1808_drv_read_256(const pcm1808_drv_t* dev, int16_t* adc_buffer)
{
    /* Parameter validation */
    if (dev == NULL || adc_buffer == NULL)
    {
        return PCM1808_DRV_ERROR; // Early return for invalid parameters, don't
                                  // log to avoid spam.
    }

    /*
     * Read 24-bit samples via I2S and DMA.
     * Returns 256 raw samples at the configured mic sample rate (typically 48
     * kHz). Any resampling/decimation is handled at a higher abstraction layer.
     */
    int32_t raw_chunk[PCM1808_DRV_SAMPLE_LEN_256];

    /*
     * Read one chunk with a bounded wait.
     * If fewer bytes than requested are available within the timeout,
     * pad the remainder with zeros (silence) to keep a stable cadence.
     */
    size_t    bytes_read = 0;
    esp_err_t result =
        i2s_read(dev->port, (void*)raw_chunk, sizeof(raw_chunk), &bytes_read,
                 pdMS_TO_TICKS(PCM1808_DRV_I2S_READ_TIMEOUT_MS));

    /* On timeout/partial availability, i2s_read may return fewer bytes. */
    if (result != ESP_OK)
    {
        /* If the driver reports a timeout explicitly, treat it as silence. */
        if (result != ESP_ERR_TIMEOUT)
        {
            return PCM1808_DRV_ERROR; // Don't log to avoid spam.
        }
    }

    /* Defensive: must be sample-aligned (32-bit words). */
    if ((bytes_read % sizeof(int32_t)) != 0)
    {
        return PCM1808_DRV_ERROR;
    }

    const size_t samples_read = bytes_read / sizeof(int32_t);
    for (size_t i = samples_read; i < (size_t)PCM1808_DRV_SAMPLE_LEN_256; i++)
    {
        raw_chunk[i] = 0;
    }

    /*
        Downscale 24 bit sample to 16 bit sample, this is decent enough audio
       quality. NOTE: The I2S communication needs a 32 bit buffer, even though
       only 24 bits of it are used.
    */
    for (int i = 0; i < PCM1808_DRV_SAMPLE_LEN_256; i++)
    {
        /* 32 bit > 24 bit. */
        int32_t sample = raw_chunk[i] >> 8;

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
        if (abs(final_sample) > PCM1808_DRV_NOISE_THRESHOLD)
        {
            adc_buffer[i] = final_sample;
        }
        else
        {
            adc_buffer[i] = 0;
        }
    }

    return PCM1808_DRV_OK;
}

int pcm1808_drv_clear_dma_buffer(const pcm1808_drv_t* dev)
{
    if (dev == NULL)
    {
        return PCM1808_DRV_ERROR;
    }

    if (i2s_zero_dma_buffer(dev->port) != ESP_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR,
                 "Failed clearing DMA buffer on port %d", dev->port);

        return PCM1808_DRV_ERROR;
    }

    BASE_LOG(dev->log, BASE_LOG_DEBUG, "DMA buffer cleared");

    return PCM1808_DRV_OK;
}

int pcm1808_drv_close(pcm1808_drv_t* dev)
{
    if (dev == NULL)
    {
        return PCM1808_DRV_ERROR;
    }

    if (i2s_zero_dma_buffer(dev->port) != ESP_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR,
                 "Failed zeroing I2S DMA buffer on port %d", dev->port);

        return PCM1808_DRV_ERROR;
    }

    if (i2s_driver_uninstall(dev->port) != ESP_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR, "Failed uninstalling I2S on port %d",
                 dev->port);

        return PCM1808_DRV_ERROR;
    }

    dev->initialized = false;

    BASE_LOG(dev->log, BASE_LOG_INFO, "closed");

    return PCM1808_DRV_OK;
}

/* ###### Private functions implementation ###### */
static int pcm1808_drv_configure_ctrl_pins_(const pcm1808_drv_config_t* cfg)
{
    if (cfg == NULL)
    {
        return PCM1808_DRV_ERROR;
    }

    if (cfg->configure_ctrl_pins == false)
    {
        return PCM1808_DRV_OK;
    }

    /*
     * NOTE:
     * Datasheet requires MD0/MD1 to be set prior to power on.
     * If the PCM1808 is already powered when ESP boots, strap pins must be
     * hard-wired.
     */
    gpio_config_t io_conf = {.pin_bit_mask = (1ULL << cfg->fmt_pin) |
                                             (1ULL << cfg->md0_pin) |
                                             (1ULL << cfg->md1_pin),
                             .mode         = GPIO_MODE_OUTPUT,
                             .pull_up_en   = GPIO_PULLUP_DISABLE,
                             .pull_down_en = GPIO_PULLDOWN_DISABLE,
                             .intr_type    = GPIO_INTR_DISABLE};

    if (gpio_config(&io_conf) != ESP_OK)
    {
        return PCM1808_DRV_ERROR;
    }

    /* FMT: 0 = I2S, 1 = Left-Justified */
    if (gpio_set_level(cfg->fmt_pin,
                       (cfg->format == PCM1808_DRV_FMT_LJ_24) ? 1 : 0) !=
        ESP_OK)
    {
        return PCM1808_DRV_ERROR;
    }

    /* MD1/MD0: master ratio selection */
    int md1 = 0;
    int md0 = 0;

    switch (cfg->md_ratio)
    {
    case PCM1808_DRV_MSTR_512FS:
    {
        md1 = 0;
        md0 = 1;
        break;
    }

    case PCM1808_DRV_MSTR_384FS:
    {
        md1 = 1;
        md0 = 0;
        break;
    }

    case PCM1808_DRV_MSTR_256FS:
    {
        md1 = 1;
        md0 = 1;
        break;
    }

    default:
        return PCM1808_DRV_ERROR;
    }

    if (gpio_set_level(cfg->md1_pin, md1) != ESP_OK)
    {
        return PCM1808_DRV_ERROR;
    }

    if (gpio_set_level(cfg->md0_pin, md0) != ESP_OK)
    {
        return PCM1808_DRV_ERROR;
    }

    return PCM1808_DRV_OK;
}

static int pcm1808_drv_configure_i2s_(const pcm1808_drv_config_t* cfg)
{
    if (cfg == NULL)
    {
        return PCM1808_DRV_ERROR;
    }

    /*
     * PCM1808 is clock MASTER -> ESP32 must be SLAVE RX.
     * We read only the LEFT channel (requested).
     */
    i2s_mode_t i2s_mode = (I2S_MODE_SLAVE | I2S_MODE_RX);

    const i2s_config_t adc_config = {
        .mode                 = i2s_mode,
        .sample_rate          = cfg->sample_rate,
        .bits_per_sample      = I2S_BITS_PER_SAMPLE_32BIT,
        .channel_format       = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count        = 3,
        /* I2S Hardware -> [Buffer 1] -> [Buffer 2] -> [Buffer 3] -> Application
                            Filling       Ready         Reading */
        .dma_buf_len        = PCM1808_DRV_DMA_BUF_LEN,
        .use_apll           = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk         = 0};

    const i2s_pin_config_t adc_pins = {.bck_io_num   = cfg->bck_pin,
                                       .ws_io_num    = cfg->ws_pin,
                                       .data_out_num = I2S_PIN_NO_CHANGE,
                                       .data_in_num  = cfg->data_in_pin};

    if (i2s_driver_install(cfg->port, &adc_config, 0, NULL) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR, "Failed installing I2S on port %d",
                 cfg->port);

        return PCM1808_DRV_ERROR;
    }

    if (i2s_set_pin(cfg->port, &adc_pins) != ESP_OK)
    {
        i2s_driver_uninstall(cfg->port); // Cleanup on failure

        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed setting I2S pins (BCK:%d WS:%d DIN:%d)", cfg->bck_pin,
                 cfg->ws_pin, cfg->data_in_pin);

        return PCM1808_DRV_ERROR;
    }

    if (i2s_zero_dma_buffer(cfg->port) != ESP_OK)
    {
        i2s_driver_uninstall(cfg->port); // Cleanup on failure

        BASE_LOG(cfg->log, BASE_LOG_ERROR, "Failed zeroing I2S DMA buffer");

        return PCM1808_DRV_ERROR;
    }

    return PCM1808_DRV_OK;
}
