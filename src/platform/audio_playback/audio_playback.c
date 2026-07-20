/** @file audio_playback.cpp
 *
 * @brief SD-card audio playback helper.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "audio_playback.h"
#include <string.h>

#define APP_LOG_TAG "platform.audio.playback"
#include "logging/app_base_log.h"
#include "logging/app_log.h"
#include "peripheral_config.h"
#include "platform/audio_io/audio_io.h"
#include "platform/audio_pipeline/audio_frame.h"
#include "sd_drv/sd_drv.h"

static sd_drv_t sd_card;              // SD card mount (shared)
static FILE*    file_incoming = NULL; // File handler for incoming call audio
static FILE*    file_outgoing = NULL; // File handler for outgoing call audio
static FILE*    file_startup  = NULL; // File handler for startup audio
static FILE*    file_reject   = NULL; // File handler for reject/end-call audio
static FILE*    file_notify   = NULL; // File handler for notify audio

int audio_playback_init()
{
    const sd_drv_config_t sd_cfg = {
        .miso_pin = SD_SPI_MISO_PIN,
        .mosi_pin = SD_SPI_MOSI_PIN,
        .clk_pin  = SD_SPI_SCK_PIN,
        .cs_pin   = SD_SPI_CS_PIN,
        .log =
            {
                .fn    = app_base_log,
                .tag   = "drv.sd.spi",
                .level = BASE_LOG_INFO,
            },
    };

    APP_LOGD("Attempting to open SD card driver.");
    // Initialize SD card once (shared for both files)
    if (sd_drv_open(&sd_card, &sd_cfg) != SD_DRV_OK)
    {
        APP_LOGE("Error opening SD card driver.");
        return AUDIO_PLAYBACK_ERROR;
    }

    // Open both files separately on the same SD card
    if (sd_drv_open_file(&sd_card, AUDIO_PLAYBACK_FILE_INCOMING,
                         &file_incoming) != SD_DRV_OK)
    {
        APP_LOGE("Error opening audio file on SD card for incoming call.");
        return AUDIO_PLAYBACK_ERROR;
    }

    if (sd_drv_open_file(&sd_card, AUDIO_PLAYBACK_FILE_OUTGOING,
                         &file_outgoing) != SD_DRV_OK)
    {
        APP_LOGE("Error opening audio file on SD card for outgoing call.");
        return AUDIO_PLAYBACK_ERROR;
    }

    if (sd_drv_open_file(&sd_card, AUDIO_PLAYBACK_FILE_STARTUP,
                         &file_startup) != SD_DRV_OK)
    {
        APP_LOGE("Error opening audio file on SD card for startup tone.");
        return AUDIO_PLAYBACK_ERROR;
    }

    if (sd_drv_open_file(&sd_card, AUDIO_PLAYBACK_FILE_REJECT, &file_reject) !=
        SD_DRV_OK)
    {
        APP_LOGE("Error opening audio file on SD card for reject tone.");
        return AUDIO_PLAYBACK_ERROR;
    }

    if (sd_drv_open_file(&sd_card, AUDIO_PLAYBACK_FILE_NOTIFY, &file_notify) !=
        SD_DRV_OK)
    {
        APP_LOGE("Error opening audio file on SD card for notify tone.");
        return AUDIO_PLAYBACK_ERROR;
    }

    APP_LOGI("Audio playback from SD card initialized.");
    return AUDIO_PLAYBACK_OK;
}

int audio_playback_reset_files()
{
    if (audio_playback_reset_file(AUDIO_PLAYBACK_INCOMING) != AUDIO_PLAYBACK_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    if (audio_playback_reset_file(AUDIO_PLAYBACK_OUTGOING) != AUDIO_PLAYBACK_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    if (audio_playback_reset_file(AUDIO_PLAYBACK_STARTUP) != AUDIO_PLAYBACK_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    if (audio_playback_reset_file(AUDIO_PLAYBACK_REJECT) != AUDIO_PLAYBACK_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    if (audio_playback_reset_file(AUDIO_PLAYBACK_NOTIFY) != AUDIO_PLAYBACK_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    return AUDIO_PLAYBACK_OK;
}

int audio_playback_reset_file(audio_playback_tone_t tone)
{
    FILE* target_file = NULL;

    switch (tone)
    {
    case AUDIO_PLAYBACK_INCOMING:
    {
        target_file = file_incoming;
        break;
    }
    case AUDIO_PLAYBACK_OUTGOING:
    {
        target_file = file_outgoing;
        break;
    }
    case AUDIO_PLAYBACK_STARTUP:
    {
        target_file = file_startup;
        break;
    }
    case AUDIO_PLAYBACK_REJECT:
    {
        target_file = file_reject;
        break;
    }
    case AUDIO_PLAYBACK_NOTIFY:
    {
        target_file = file_notify;
        break;
    }
    default:
    {
        APP_LOGE("Invalid tone selection in audio_playback_play: %d",
                 (int)tone);
        return AUDIO_PLAYBACK_ERROR;
    }
    }

    if (target_file == NULL)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    if (sd_drv_seek(target_file, 0) != SD_DRV_OK)
    {
        return AUDIO_PLAYBACK_ERROR;
    }

    return AUDIO_PLAYBACK_OK;
}

int audio_playback_play(audio_playback_tone_t tone)
{
    uint8_t        read_sd_buffer[2 * AUDIO_FRAME_SAMPLES];
    int16_t        pcm_buffer[AUDIO_FRAME_SAMPLES];
    static int16_t last_valid_incoming[AUDIO_FRAME_SAMPLES] = {0};
    static int16_t last_valid_outgoing[AUDIO_FRAME_SAMPLES] = {0};

    FILE*    target_file       = NULL;
    int16_t* last_valid_buffer = NULL;
    bool     loop_on_eof       = false;
    int      bytes_read        = 0;

    switch (tone)
    {
    case AUDIO_PLAYBACK_INCOMING:
    {
        target_file       = file_incoming;
        last_valid_buffer = last_valid_incoming;
        loop_on_eof       = true;
        break;
    }
    case AUDIO_PLAYBACK_OUTGOING:
    {
        target_file       = file_outgoing;
        last_valid_buffer = last_valid_outgoing;
        loop_on_eof       = true;
        break;
    }
    case AUDIO_PLAYBACK_STARTUP:
    {
        target_file = file_startup;
        loop_on_eof = false;
        break;
    }
    case AUDIO_PLAYBACK_REJECT:
    {
        target_file = file_reject;
        loop_on_eof = false;
        break;
    }
    case AUDIO_PLAYBACK_NOTIFY:
    {
        target_file = file_notify;
        loop_on_eof = false;
        break;
    }
    default:
    {
        return AUDIO_PLAYBACK_ERROR;
    }
    }

    bytes_read =
        sd_drv_read(target_file, read_sd_buffer, sizeof(read_sd_buffer));

    if (bytes_read <= 0)
    {
        if (loop_on_eof == true)
        {
            sd_drv_seek(target_file, 0);
            bytes_read = sd_drv_read(target_file, read_sd_buffer,
                                     sizeof(read_sd_buffer));
        }
        else
        {
            return AUDIO_PLAYBACK_EOF;
        }
    }

    if (bytes_read > 0)
    {
        if (bytes_read == (int)sizeof(read_sd_buffer))
        {
            memcpy(pcm_buffer, read_sd_buffer, sizeof(read_sd_buffer));
            if (last_valid_buffer != NULL)
            {
                memcpy(last_valid_buffer, pcm_buffer, sizeof(pcm_buffer));
            }

            if (audio_io_write_frame(pcm_buffer) != AUDIO_IO_OK)
            {
                return AUDIO_PLAYBACK_ERROR;
            }
        }
        else
        {
            if (last_valid_buffer == NULL)
            {
                memset(pcm_buffer, 0, sizeof(pcm_buffer));
                memcpy(pcm_buffer, read_sd_buffer, (size_t)bytes_read);

                if (audio_io_write_frame(pcm_buffer) != AUDIO_IO_OK)
                {
                    return AUDIO_PLAYBACK_ERROR;
                }

                return AUDIO_PLAYBACK_EOF;
            }

            if (audio_io_write_frame(last_valid_buffer) != AUDIO_IO_OK)
            {
                return AUDIO_PLAYBACK_ERROR;
            }
        }
        return AUDIO_PLAYBACK_OK;
    }

    return AUDIO_PLAYBACK_ERROR;
}
