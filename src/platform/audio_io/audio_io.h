/** @file audio_io.h
 *
 * @brief Audio input/output hardware abstraction (microphone and speaker).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __AUDIO_IO_H__
#define __AUDIO_IO_H__

#include <stdint.h>

#include "platform/audio_pipeline/audio_frame.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Global defines and switches ###### */
#define AUDIO_IO_OK 0
#define AUDIO_IO_ERROR -1
#define AUDIO_IO_READ_FRAME_NOT_READY_YET -2

#define I

/* Backwards-compatible aliases (prefer AUDIO_FRAME_* in new code). */
#define AUDIO_IO_SYSTEM_SAMPLE_RATE_HZ AUDIO_FRAME_SAMPLE_RATE_HZ
#define AUDIO_IO_FRAME_SAMPLES AUDIO_FRAME_SAMPLES

    /* ###### Global variables and structs ###### */

    /* ###### Header functions ###### */
    /**
     * @brief   Initialize audio I/O hardware (microphone and speaker).
     *
     * @return  AUDIO_IO_OK on success, AUDIO_IO_ERROR on failure.
     */
    int audio_io_init();

    /**
     * @brief   Read one audio frame from the microphone.
     *
     * @param[out] buffer   Destination buffer for 16-bit PCM samples.
     *                      Must have size AUDIO_IO_FRAME_SAMPLES elements.
     *
     * @return  AUDIO_IO_OK when a full frame is available.
     * @return  AUDIO_IO_READ_FRAME_NOT_READY_YET when only a partial frame was produced.
     *          In this case, the implementation may have written the first N samples into
     *          @p buffer and the caller must preserve and pass the same buffer again on
     *          subsequent calls until AUDIO_IO_OK is returned.
     *
     * @return  AUDIO_IO_ERROR on failure.
     */
    int audio_io_read_frame(int16_t *buffer);

    /**
     * @brief   Write one audio frame to the speaker.
     *
     * @param[in] buffer    Source buffer containing 16-bit PCM samples.
     *                      Must have size AUDIO_IO_FRAME_SAMPLES elements.
     *
     * @return  AUDIO_IO_OK on success, AUDIO_IO_ERROR on failure.
     */
    int audio_io_write_frame(const int16_t *buffer);

    /**
     * @brief   Clear DMA buffers of microphone and speaker drivers.
     *
     * @return  void
     */
    void audio_io_clear_buffers();

#ifdef __cplusplus
}
#endif

#endif /* __AUDIO_IO_H__ */
