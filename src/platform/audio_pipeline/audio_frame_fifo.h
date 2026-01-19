/** @file audio_frame_fifo.h
 *
 * @brief Non-blocking FIFO for fixed-size audio frames (single-loop friendly).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __AUDIO_FRAME_FIFO_H__
#define __AUDIO_FRAME_FIFO_H__

#include <stdint.h>

#include "platform/audio_pipeline/audio_frame.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Return codes ###### */
#define AUDIO_FRAME_FIFO_OK 0
#define AUDIO_FRAME_FIFO_ERROR -1

    /* ###### Public types ###### */

    typedef enum
    {
        AUDIO_FRAME_FIFO_OVERFLOW_DROP_NEWEST = 0,  ///< If full, reject the new frame.
        AUDIO_FRAME_FIFO_OVERFLOW_OVERWRITE_OLDEST, ///< If full, discard the oldest frame to make room for the new one.

    } audio_frame_fifo_overflow_policy_t;

    typedef struct
    {
        /* Backing storage owned by the caller (static/global recommended). */
        audio_frame_t *frames;
        uint16_t capacity;

        /* Ring indices. */
        uint16_t head;
        uint16_t tail;
        uint16_t count;

        /* Policy + stats. */
        audio_frame_fifo_overflow_policy_t overflow_policy;
        uint32_t dropped_frames;

    } audio_frame_fifo_t;

    /* ###### Public API ###### */

    /**
     * @brief Initialize a FIFO with caller-provided storage.
     *
     * @param[out] fifo FIFO instance to initialize.
     * @param[in] storage Backing array of frames.
     * @param[in] capacity_frames Number of frames in @p storage.
     * @param[in] overflow_policy Overflow behavior when FIFO is full.
     *
     * @return AUDIO_FRAME_FIFO_OK on success, AUDIO_FRAME_FIFO_ERROR on invalid args.
     */
    int audio_frame_fifo_init(audio_frame_fifo_t *fifo,
                              audio_frame_t *storage,
                              uint16_t capacity_frames,
                              audio_frame_fifo_overflow_policy_t overflow_policy);

    /**
     * @brief Clear FIFO contents and reset counters.
     *
     * @param[in,out] fifo FIFO instance.
     * @return AUDIO_FRAME_FIFO_OK on success, AUDIO_FRAME_FIFO_ERROR on invalid args.
     */
    int audio_frame_fifo_clear(audio_frame_fifo_t *fifo);

    /**
     * @brief Get the current fill level.
     *
     * @param[in] fifo FIFO instance.
     *
     * @return Current number of queued frames (0 if @p fifo is NULL).
     */
    uint16_t get_audio_frame_fifo_count(const audio_frame_fifo_t *fifo);

    /**
     * @brief Get FIFO capacity.
     *
     * @param[in] fifo FIFO instance.
     *
     * @return Capacity in frames (0 if @p fifo is NULL).
     */
    uint16_t get_audio_frame_fifo_capacity(const audio_frame_fifo_t *fifo);

    /**
     * @brief Get the number of dropped frames due to overflow.
     *
     * @param[in] fifo FIFO instance.
     *
     * @return Drop counter (0 if @p fifo is NULL).
     */
    uint32_t get_audio_frame_fifo_dropped(const audio_frame_fifo_t *fifo);

    /**
     * @brief Push one frame into the FIFO (non-blocking).
     *
     * @param[in,out] fifo FIFO instance.
     * @param[in] frame Frame to enqueue.
     *
     * @return AUDIO_FRAME_FIFO_OK on success, AUDIO_FRAME_FIFO_ERROR on invalid args or full (DROP_NEWEST).
     */
    int audio_frame_fifo_push(audio_frame_fifo_t *fifo,
                              const audio_frame_t *frame);

    /**
     * @brief Pop one frame from the FIFO (non-blocking).
     *
     * @param[in,out] fifo FIFO instance.
     * @param[out] out_frame Destination frame.
     *
     * @return AUDIO_FRAME_FIFO_OK on success, AUDIO_FRAME_FIFO_ERROR if empty or invalid args.
     */
    int audio_frame_fifo_pop(audio_frame_fifo_t *fifo,
                             audio_frame_t *out_frame);

#ifdef __cplusplus
}
#endif

#endif /* __AUDIO_FRAME_FIFO_H__ */
