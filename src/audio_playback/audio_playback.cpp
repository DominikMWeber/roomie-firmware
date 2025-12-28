/** @file audio_playback.cpp
 *
 * @brief SD-card audio playback helper.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "audio_playback.h"
//
#define APP_LOG_TAG "audio.playback"
#include "logging/app_log.h"
//
#include <Arduino.h>
#include "peripheral_config.h"
#include "sd_drv.h"
#include "audio_io/audio_io.h"

static sd_drv_t sd_in;
static sd_drv_t sd_out;

int audio_playback_init()
{
    const sd_drv_config_t sd_cfg = {.cs_pin = SD_SPI_CS_PIN};

    if (sd_drv_open(&sd_in, &sd_cfg) != SD_DRV_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    if (sd_drv_open_file(&sd_in, "/in.raw") != SD_DRV_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    if (sd_drv_open(&sd_out, &sd_cfg) != SD_DRV_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    if (sd_drv_open_file(&sd_out, "/out.raw") != SD_DRV_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    return AUDIO_PLAYBACK_OK;
}

void audio_playback_reset_files()
{
    sd_drv_seek(&sd_in, 0);
    sd_drv_seek(&sd_out, 0);
}

int audio_playback_play(audio_playback_tone_t tone)
{
    uint8_t read_sd_buffer[2 * AUDIO_IO_FRAME_SAMPLES];
    int16_t pcm_buffer[AUDIO_IO_FRAME_SAMPLES];
    int bytes_read = 0;

    if (AUDIO_PLAYBACK_INCOMING == tone)
    {
        bytes_read = sd_drv_read(&sd_in, read_sd_buffer, sizeof(read_sd_buffer));
        if (0 >= bytes_read)
        {
            sd_drv_seek(&sd_in, 0);
            bytes_read = sd_drv_read(&sd_in, read_sd_buffer, sizeof(read_sd_buffer));
        }
    }
    else
    {
        bytes_read = sd_drv_read(&sd_out, read_sd_buffer, sizeof(read_sd_buffer));
        if (0 >= bytes_read)
        {
            sd_drv_seek(&sd_out, 0);
            bytes_read = sd_drv_read(&sd_out, read_sd_buffer, sizeof(read_sd_buffer));
        }
    }

    static int16_t last_valid_buffer[AUDIO_IO_FRAME_SAMPLES] = {0};

    if (0 < bytes_read)
    {
        if ((int)sizeof(read_sd_buffer) == bytes_read)
        {
            memcpy(pcm_buffer, read_sd_buffer, sizeof(read_sd_buffer));
            memcpy(last_valid_buffer, pcm_buffer, sizeof(pcm_buffer));
            if (audio_io_write_frame(pcm_buffer) != AUDIO_IO_OK)
            {
                return AUDIO_PLAYBACK_ERROR;
            }
        }
        else
        {
            if (audio_io_write_frame(last_valid_buffer) != AUDIO_IO_OK)
            {
                return AUDIO_PLAYBACK_ERROR;
            }
        }
        return AUDIO_PLAYBACK_OK;
    }

    return AUDIO_PLAYBACK_ERROR;
}
