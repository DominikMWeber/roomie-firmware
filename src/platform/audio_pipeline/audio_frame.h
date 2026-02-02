/** @file audio_frame.h
 *
 * @brief Shared audio frame definitions (logical audio domain).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __AUDIO_FRAME_H__
#define __AUDIO_FRAME_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Global defines and switches ###### */

/*
 * Logical system audio contract.
 *
 * One "frame" is the common unit that moves through the application pipeline.
 * At 8 kHz and 256 samples, one frame corresponds to 32 ms.
 */
#define AUDIO_FRAME_SAMPLE_RATE_HZ 8000 // NOTE: Do NOT change this without 
#define AUDIO_FRAME_SAMPLES 256
#define AUDIO_FRAME_PERIOD_MS ((AUDIO_FRAME_SAMPLES * 1000) / AUDIO_FRAME_SAMPLE_RATE_HZ)

    /* Optional: convenient container for a full frame. */
    typedef struct
    {
        int16_t samples[AUDIO_FRAME_SAMPLES];
        uint32_t seq;

    } audio_frame_t;

#ifdef __cplusplus
}
#endif

#endif /* __AUDIO_FRAME_H__ */
