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

/* ###### Global defines and switches ###### */

/*
 * Logical system audio contract.
 *
 * One "frame" is the common unit that moves through the application pipeline.
 * At 16 kHz and 256 samples, one frame corresponds to 16 ms.
 */
#define AUDIO_FRAME_SAMPLE_RATE_HZ                                             \
    16000 // Will also define audio pipeline latency together with
          // AUDIO_FRAME_SAMPLES
#define AUDIO_FRAME_SAMPLES                                                    \
    256 // Defines WiFi payload data chunks size, defines audio pipeline latency
        // together with AUDIO_FRAME_SAMPLE_RATE_HZ
#define AUDIO_FRAME_PERIOD_MS                                                  \
    ((AUDIO_FRAME_SAMPLES * 1000) /                                            \
     AUDIO_FRAME_SAMPLE_RATE_HZ) // NOTE: Expression shall yield an integer
                                 // value! Otherwise the audio pipeline will
                                 // become out of sync over time!

/* Optional: convenient container for a full frame. */
typedef struct
{
    int16_t  samples[AUDIO_FRAME_SAMPLES];
    uint32_t seq;

} audio_frame_t;

#endif /* __AUDIO_FRAME_H__ */
