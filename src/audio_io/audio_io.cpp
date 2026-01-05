/** @file audio_io.cpp
 *
 * @brief Audio I/O hardware abstraction (microphone and speaker).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "audio_io.h"
// Logging includes
#define APP_LOG_TAG "audio.io"
#include "logging/app_log.h"
#include "logging/app_base_log.h"
// Library includes
#include "peripheral_config.h"
#include "inmp441_drv.h"
#include "max98357a_drv.h"

/* ###### Private variables ###### */
static inmp441_drv_t mic_drv_dev;   // Microphone driver instance (INMP MEMS I2S)
static max98357a_drv_t spk_drv_dev; // Speaker driver instance

/* ###### Public function implementation ###### */
int audio_io_init()
{
    /* Microphone Setup */
    const inmp441_drv_config_t mic_drv_config = {
        .port = I2S_MIC_PORT,
        .bck_pin = MIC_SCK_PIN,
        .ws_pin = MIC_WS_PIN,
        .data_in_pin = MIC_SD_PIN,
        .sample_rate = AUDIO_IO_SAMPLE_RATE_HZ,
        .gain_shift = INMP441_DRV_GAIN_16X,
        .log =
            {
                .fn = app_base_log,
                .tag = "drv.mic",
                .level = BASE_LOG_INFO,
            },
    };

    if (inmp441_drv_open(&mic_drv_dev, &mic_drv_config) != INMP441_DRV_OK)
    {
        return AUDIO_IO_ERROR;
    }

    /* Speaker Setup */
    const max98357a_drv_config_t spk_drv_config = {
        .port = I2S_SPK_PORT,
        .bck_pin = SPK_SCK_PIN,
        .ws_pin = SPK_WS_PIN,
        .data_out_pin = SPK_SD_PIN,
        .gain_pin = SPK_GAIN_PIN,
        .high_gain = false, // Start with LOW gain to reduce noise
        .sample_rate = AUDIO_IO_SAMPLE_RATE_HZ,
        .log =
            {
                .fn = app_base_log,
                .tag = "drv.spk",
                .level = BASE_LOG_INFO,
            },
    };

    if (max98357a_drv_open(&spk_drv_dev, &spk_drv_config) != MAX98357A_DRV_OK)
    {
        return AUDIO_IO_ERROR;
    }

    return AUDIO_IO_OK;
}

int audio_io_read_frame(int16_t *buffer)
{
    if (NULL == buffer)
    {
        return AUDIO_IO_ERROR;
    }

    if (inmp441_drv_read_256(&mic_drv_dev, buffer) != INMP441_DRV_OK)
    {
        return AUDIO_IO_ERROR;
    }

    return AUDIO_IO_OK;
}

int audio_io_write_frame(const int16_t *buffer)
{
    if (NULL == buffer)
    {
        return AUDIO_IO_ERROR;
    }

    max98357a_drv_write_256(&spk_drv_dev, buffer); // TODO: Check non-existent error code

    return AUDIO_IO_OK;
}

void audio_io_clear_buffers()
{
    inmp441_drv_clear_dma_buffer(&mic_drv_dev);
    max98357a_drv_clear_dma_buffer(&spk_drv_dev);
}
