/** @file audio_io.cpp
 *
 * @brief Audio I/O hardware abstraction (microphone and speaker).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "audio_io.h"

#define APP_LOG_TAG "platform.audio.io"
#include "logging/app_log.h"
#include "logging/app_base_log.h"
#include "peripheral_config.h"
#include "max98357a_drv/max98357a_drv.h"

#if ROOMIE_MIC_TYPE == 1 // PCM1808
#include "pcm1808_drv/pcm1808_drv.h"
#include "../../lib/emb_dsp_lib/include/emb_dsp/core/fir.h" // TODO: Replace with decim filter in /chains
#else                                                       // INMP441
#include "inmp441_drv/inmp441_drv.h"
#endif

/* ###### Private defines ###### */

/* ###### Private variables ###### */
static max98357a_drv_t spk_drv_dev; // Speaker driver instance

#if ROOMIE_MIC_TYPE == 1 // PCM1808

#define AUDIO_IO_DECIM_FACTOR 3 // 48kHz -> 16kHz
static const int AUDIO_IO_PCM_SAMPLE_RATE_HZ = 48000;
static pcm1808_drv_t mic_drv_dev; // Microphone driver instance (PCM1808)

/*
 * Mic resampling state.
 * We read 256 raw samples @ 48 kHz and decimate-by-3 into the 16 kHz logical audio domain.
 * This is designed to be "non-blocking" at the frame-assembly level (may return NOT_READY_YET).
 */
static int16_t mic_raw_48k_buffer[256] = {0};
static uint16_t mic_raw_48k_index = 256; // 0..256, 256 means "buffer empty"
static uint8_t mic_decim_phase = 0;      // 0..(AUDIO_IO_DECIM_FACTOR-1)
static uint16_t mic_out_index = 0;       // 0..AUDIO_IO_FRAME_SAMPLES
#else
static inmp441_drv_t mic_drv_dev; // Microphone driver instance (INMP MEMS I2S)
#endif

/* ###### Public function implementation ###### */
int audio_io_init()
{
    /* Microphone Setup */
#if ROOMIE_MIC_TYPE == 1 // PCM1808

    static const pcm1808_drv_config_t mic_drv_config =
        {
            .port = I2S_MIC_PORT,
            .bck_pin = MIC_SCK_PIN,
            .ws_pin = MIC_WS_PIN,
            .data_in_pin = MIC_SD_PIN,
            .configure_ctrl_pins = false,               // Pins are hardwired
            .sample_rate = AUDIO_IO_PCM_SAMPLE_RATE_HZ, // 48kHz, derived from 12.288 MHz (fixed by hardware oscillator) / 256 (configurable with hw pins)
            .gain_shift = PCM1808_DRV_GAIN_1X,          // Unity gain
            .log =
                {
                    .fn = app_base_log,
                    .tag = "drv.mic",
                    .level = BASE_LOG_INFO,
                },
        };

    if (pcm1808_drv_open(&mic_drv_dev, &mic_drv_config) != PCM1808_DRV_OK)
    {
        APP_LOGE("Error opening PCM1808 microphone driver.");
        return AUDIO_IO_ERROR;
    }

#else // INMP441

    const inmp441_drv_config_t mic_drv_config = {
        .port = I2S_MIC_PORT,
        .bck_pin = MIC_SCK_PIN,
        .ws_pin = MIC_WS_PIN,
        .data_in_pin = MIC_SD_PIN,
        .sample_rate = AUDIO_FRAME_SAMPLE_RATE_HZ,
        .gain_shift = INMP441_DRV_GAIN_16X,
        .log =
            {
                .fn = app_base_log,
                .tag = "drv.mic",
                .level = BASE_LOG_DEBUG,
            },
    };

    APP_LOGD("Attempting to open INMP441 microphone driver.");
    if (inmp441_drv_open(&mic_drv_dev, &mic_drv_config) != INMP441_DRV_OK)
    {
        APP_LOGE("Error opening INMP441 microphone driver.");
        return AUDIO_IO_ERROR;
    }

#endif

    /* Speaker Setup */
    const max98357a_drv_config_t spk_drv_config = {
        .port = I2S_SPK_PORT,
        .bck_pin = SPK_SCK_PIN,
        .ws_pin = SPK_WS_PIN,
        .data_out_pin = SPK_SD_PIN,
        .gain_pin = SPK_GAIN_PIN,
        .high_gain = false, // Start with LOW gain to reduce noise
        .sample_rate = AUDIO_FRAME_SAMPLE_RATE_HZ,
        .log =
            {
                .fn = app_base_log,
                .tag = "drv.spk",
                .level = BASE_LOG_DEBUG,
            },
    };

    APP_LOGD("Attempting to open MAX98357 speaker driver.");
    if (max98357a_drv_open(&spk_drv_dev, &spk_drv_config) != MAX98357A_DRV_OK)
    {
        APP_LOGE("Error opening MAX98357 speaker driver.");
        return AUDIO_IO_ERROR;
    }

    APP_LOGI("Audio io platform initialized.");
    return AUDIO_IO_OK;
}

int audio_io_read_frame(int16_t *buffer)
{
    if (buffer == NULL)
    {
        return AUDIO_IO_ERROR;
    }

#if ROOMIE_MIC_TYPE == 1 // PCM1808

    /* Read a new raw 48 kHz block only when the previous one is fully consumed. */
    if (mic_raw_48k_index >= 256)
    {
        if (pcm1808_drv_read_256(&mic_drv_dev, mic_raw_48k_buffer) != PCM1808_DRV_OK)
        {
            return AUDIO_IO_ERROR;
        }
        mic_raw_48k_index = 0;
    }

    /* FIR Anti-Alias Filter for decimation from 48 kHz to 16 kHz, cutoff 7 kHz */
    // TODO: filter mic_raw_48k_buffer with state across blocks.

    /*
     * Decimate-by-3 with phase tracking.
     * Stop when either raw block is consumed or the caller's frame is full.
     * Leftover raw samples remain in mic_raw_48k_buffer for the next call.
     */
    while (mic_raw_48k_index < 256 && mic_out_index < AUDIO_IO_FRAME_SAMPLES)
    {
        const int16_t in_sample = mic_raw_48k_buffer[mic_raw_48k_index];
        mic_raw_48k_index++;

        if (mic_decim_phase == 0)
        {
            buffer[mic_out_index] = in_sample;
            mic_out_index++;
            mic_decim_phase = 1;
        }
        else
        {
            mic_decim_phase++;
            if (mic_decim_phase >= AUDIO_IO_DECIM_FACTOR)
            {
                mic_decim_phase = 0;
            }
        }
    }

    if (mic_out_index < AUDIO_IO_FRAME_SAMPLES)
    {
        return AUDIO_IO_READ_FRAME_NOT_READY_YET;
    }

    mic_out_index = 0;

    return AUDIO_IO_OK;

#else // INMP441

    if (inmp441_drv_read_256(&mic_drv_dev, buffer) != INMP441_DRV_OK)
    {
        return AUDIO_IO_ERROR;
    }

    return AUDIO_IO_OK;

#endif
}

int audio_io_write_frame(const int16_t *buffer)
{
    if (buffer == NULL)
    {
        return AUDIO_IO_ERROR;
    }

    max98357a_drv_write_256(&spk_drv_dev, buffer); // TODO: Check non-existent error code

    return AUDIO_IO_OK;
}

void audio_io_clear_buffers()
{
#if ROOMIE_MIC_TYPE == 1 // PCM1808
    pcm1808_drv_clear_dma_buffer(&mic_drv_dev);

    /* Reset resampling state to avoid mixing old/new audio after a clear. */
    mic_raw_48k_index = 256;
    mic_decim_phase = 0;
    mic_out_index = 0;
#else
    inmp441_drv_clear_dma_buffer(&mic_drv_dev);
#endif

    max98357a_drv_clear_dma_buffer(&spk_drv_dev);
}
