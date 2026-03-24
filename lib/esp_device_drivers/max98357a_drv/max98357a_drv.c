/* ###### Includes ###### */
#include "max98357a_drv.h"
//
#include <stdint.h>
#include <stddef.h>
//
#include <driver/i2s.h>
#include <driver/gpio.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

/* ###### Private defines ###### */
#define MAX98357A_DRV_DMA_BUF_LEN 256
#define MAX98357A_DRV_SAMPLE_LEN_256 256
#define MAX98357A_DRV_SAMPLE_LEN_512 512

/*
 * Bounded write timeout to avoid stalling the whole system if I2S TX stops
 * (e.g. TX DMA full or peripheral misconfigured).
 */
#define MAX98357A_DRV_I2S_WRITE_TIMEOUT_MS 50

/* ###### Private variables ###### */

/* ###### Private functions ###### */

/* ###### Public function implementation ###### */
int max98357a_drv_open(max98357a_drv_t *dev, const max98357a_drv_config_t *cfg)
{
    if (dev == NULL || cfg == NULL)
    {
        return MAX98357A_DRV_ERROR;
    }

    /* Prevent double initialization */
    if (dev->initialized == true)
    {
        BASE_LOG(cfg->log, BASE_LOG_WARN, "Speaker already initialized");
        return MAX98357A_DRV_OK;
    }

    /* Validate configuration parameters */
    if (cfg->sample_rate <= 0 || cfg->sample_rate > 192000)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "invalid sample rate");

        return MAX98357A_DRV_ERROR;
    }

    if (cfg->port != I2S_NUM_0 && cfg->port != I2S_NUM_1)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "invalid I2S port");

        return MAX98357A_DRV_ERROR;
    }

    /* Copy fields from config to driver handle. */
    dev->port = cfg->port;
    dev->sd_mode_pin = cfg->sd_mode_pin;
    dev->log = cfg->log;

    /* Configure speaker and I2S settings. */
    i2s_mode_t i2s_mode = (I2S_MODE_MASTER | I2S_MODE_TX);

    const i2s_config_t spk_config = {
        .mode = i2s_mode,
        .sample_rate = cfg->sample_rate,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 3,
        /* Application -> [Buffer 1] -> [Buffer 2] -> [Buffer 3] -> I2S Hardware
                            Filling       Ready         Reading */
        .dma_buf_len = MAX98357A_DRV_DMA_BUF_LEN,
        .use_apll = true,
        .tx_desc_auto_clear = true,
        .fixed_mclk = 0};

    const i2s_pin_config_t spk_pins = {
        .bck_io_num = cfg->bck_pin,
        .ws_io_num = cfg->ws_pin,
        .data_out_num = cfg->data_out_pin,
        .data_in_num = I2S_PIN_NO_CHANGE};

    if (i2s_driver_install(cfg->port, &spk_config, 0, NULL) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed installing I2S on port %d", cfg->port);

        return MAX98357A_DRV_ERROR;
    }

    if (i2s_set_pin(cfg->port, &spk_pins) != ESP_OK)
    {
        i2s_driver_uninstall(cfg->port);

        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed setting I2S pins (BCK:%d WS:%d DOUT:%d)",
                 cfg->bck_pin, cfg->ws_pin, cfg->data_out_pin);

        return MAX98357A_DRV_ERROR;
    }

    if (i2s_zero_dma_buffer(cfg->port) != ESP_OK)
    {
        i2s_driver_uninstall(cfg->port);

        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed zeroing I2S DMA buffer");

        return MAX98357A_DRV_ERROR;
    }

    /* Configure SD_MODE pin for MAX98357A */
    if (cfg->sd_mode_pin >= 0)
    {
        gpio_config_t sd_mode_pin_config = {
            .pin_bit_mask = (1ULL << cfg->sd_mode_pin),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE};

        if (gpio_config(&sd_mode_pin_config) != ESP_OK)
        {
            i2s_driver_uninstall(cfg->port);

            BASE_LOG(cfg->log, BASE_LOG_ERROR,
                     "Failed configuring GPIO %d for SD_MODE control", cfg->sd_mode_pin);

            return MAX98357A_DRV_ERROR;
        }

        /* Set initial SD_MODE state from configuration. */
        if (max98357a_drv_set_enabled(dev, cfg->start_enabled) != MAX98357A_DRV_OK)
        {
            i2s_driver_uninstall(cfg->port);

            BASE_LOG(cfg->log, BASE_LOG_ERROR,
                     "Failed setting initial SD_MODE state on GPIO %d", cfg->sd_mode_pin);

            return MAX98357A_DRV_ERROR;
        }
    }

    dev->initialized = true;

    BASE_LOG(cfg->log, BASE_LOG_INFO,
             "open: sr=%d enabled=%d",
             cfg->sample_rate, cfg->start_enabled);

    return MAX98357A_DRV_OK;
}

void max98357a_drv_write_256_to_512(const max98357a_drv_t *dev, const int16_t *spk_buffer)
{
    if (dev == NULL || spk_buffer == NULL)
    {
        return;
    }

    static int16_t extended_spk_buffer[MAX98357A_DRV_SAMPLE_LEN_512];
    size_t bytes_written;

    for (int i = 0; i < MAX98357A_DRV_SAMPLE_LEN_256; ++i)
    {
        extended_spk_buffer[2 * i] = spk_buffer[i];     // Left
        extended_spk_buffer[2 * i + 1] = spk_buffer[i]; // Right
    }

    esp_err_t result = i2s_write(dev->port,
                                 (void *)extended_spk_buffer,
                                 sizeof(extended_spk_buffer),
                                 &bytes_written,
                                 pdMS_TO_TICKS(MAX98357A_DRV_I2S_WRITE_TIMEOUT_MS));
    if (result != ESP_OK)
    {
        /* Drop audio on timeout/error to keep the system responsive. */
        return;
    }
}

void max98357a_drv_write_256(const max98357a_drv_t *dev, const int16_t *spk_buffer)
{
    if (dev == NULL || spk_buffer == NULL)
    {
        return;
    }

    size_t bytes_written;

    esp_err_t result = i2s_write(dev->port,
                                 (void *)spk_buffer,
                                 sizeof(int16_t) * MAX98357A_DRV_SAMPLE_LEN_256,
                                 &bytes_written,
                                 pdMS_TO_TICKS(MAX98357A_DRV_I2S_WRITE_TIMEOUT_MS));
    if (result != ESP_OK)
    {
        /* Drop audio on timeout/error to keep the system responsive. */
        return;
    }
}

int max98357a_drv_clear_dma_buffer(const max98357a_drv_t *dev)
{
    if (dev == NULL)
    {
        return MAX98357A_DRV_ERROR;
    }

    if (i2s_zero_dma_buffer(dev->port) != ESP_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR,
                 "Failed clearing DMA buffer on port %d", dev->port);

        return MAX98357A_DRV_ERROR;
    }

    BASE_LOG(dev->log, BASE_LOG_DEBUG,
             "DMA buffer cleared");

    return MAX98357A_DRV_OK;
}

int max98357a_drv_close(max98357a_drv_t *dev)
{
    if (dev == NULL)
    {
        return MAX98357A_DRV_ERROR;
    }

    if (max98357a_drv_set_enabled(dev, false) != MAX98357A_DRV_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR,
                 "Failed setting SD_MODE to shutdown");

        return MAX98357A_DRV_ERROR;
    }

    if (i2s_zero_dma_buffer(dev->port) != ESP_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR,
                 "Failed zeroing DMA buffer");

        return MAX98357A_DRV_ERROR;
    }

    if (i2s_driver_uninstall(dev->port) != ESP_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR,
                 "Failed uninstalling I2S");

        return MAX98357A_DRV_ERROR;
    }

    dev->initialized = false;

    BASE_LOG(dev->log, BASE_LOG_INFO,
             "closed");

    return MAX98357A_DRV_OK;
}

int max98357a_drv_set_enabled(max98357a_drv_t *dev, bool enabled)
{
    if (dev == NULL || dev->sd_mode_pin < 0)
    {
        return MAX98357A_DRV_ERROR;
    }

    if (gpio_set_level(dev->sd_mode_pin, enabled ? 1 : 0) != ESP_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR,
                 "Failed setting SD_MODE=%d on GPIO %d", enabled, dev->sd_mode_pin);

        return MAX98357A_DRV_ERROR;
    }

    BASE_LOG(dev->log, BASE_LOG_INFO,
             "set SD_MODE: enabled=%d", enabled);

    return MAX98357A_DRV_OK;
}

/* ###### Private functions implementation ###### */