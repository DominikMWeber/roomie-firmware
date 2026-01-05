/** @file audio_playback.cpp
 *
 * @brief SD-card audio playback helper.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "audio_playback.h"
#include <string.h>
// Logging includes
#define APP_LOG_TAG "audio.playback"
#include "logging/app_log.h"
#include "logging/app_base_log.h"
// Library includes
#include "sd_drv.h"
// Application includes
#include "peripheral_config.h"
#include "audio_io/audio_io.h"

static sd_drv_t sd_card;           // SD card mount (shared)
static FILE *file_incoming = NULL; // File handler for incoming call audio
static FILE *file_outgoing = NULL; // File handler for outgoing call audio

int audio_playback_init()
{
    const sd_drv_config_t sd_cfg = {
        .miso_pin = SD_SPI_MISO_PIN,
        .mosi_pin = SD_SPI_MOSI_PIN,
        .clk_pin = SD_SPI_SCK_PIN,
        .cs_pin = SD_SPI_CS_PIN,
        .log =
            {
                .fn = app_base_log,
                .tag = "drv.sd.spi",
                .level = BASE_LOG_INFO,
            },
    };

    // Initialize SD card once (shared for both files)
    if (sd_drv_open(&sd_card, &sd_cfg) != SD_DRV_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    // Open both files separately on the same SD card
    if (sd_drv_open_file(&sd_card, "/in.raw", &file_incoming) != SD_DRV_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    if (sd_drv_open_file(&sd_card, "/out.raw", &file_outgoing) != SD_DRV_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    return AUDIO_PLAYBACK_OK;
}

void audio_playback_reset_files()
{
    sd_drv_seek(file_incoming, 0);
    sd_drv_seek(file_outgoing, 0);
}

int audio_playback_play(audio_playback_tone_t tone)
{
    uint8_t read_sd_buffer[2 * AUDIO_IO_FRAME_SAMPLES];
    int16_t pcm_buffer[AUDIO_IO_FRAME_SAMPLES];
    int bytes_read = 0;

    if (AUDIO_PLAYBACK_INCOMING == tone)
    {
        bytes_read = sd_drv_read(file_incoming, read_sd_buffer, sizeof(read_sd_buffer));

        if (0 >= bytes_read)
        {
            sd_drv_seek(file_incoming, 0);
            bytes_read = sd_drv_read(file_incoming, read_sd_buffer, sizeof(read_sd_buffer));
        }
    }
    else
    {
        bytes_read = sd_drv_read(file_outgoing, read_sd_buffer, sizeof(read_sd_buffer));

        if (0 >= bytes_read)
        {
            sd_drv_seek(file_outgoing, 0);
            bytes_read = sd_drv_read(file_outgoing, read_sd_buffer, sizeof(read_sd_buffer));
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
