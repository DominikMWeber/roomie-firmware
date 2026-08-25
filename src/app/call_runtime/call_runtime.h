/** @file call_runtime.h
 *
 * @brief This module establishes and maintains a call.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __CALL_RUNTIME_H__
#define __CALL_RUNTIME_H__

#include "platform/audio_playback/audio_playback.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define CALL_RUNTIME_OK    0
#define CALL_RUNTIME_ERROR -1

    /* ###### Init functions ###### */

    /**
     * @brief   Initializes the hardware for a call.
     *
     * @return  CALL_RUNTIME_OK on success, CALL_RUNTIME_ERROR on failure
     */
    int call_runtime_init_hardware();

    /**
     * @brief   Initializes the network stream functionality for a call.
     *
     * @return  CALL_RUNTIME_OK on success, CALL_RUNTIME_ERROR on failure.
     */
    int call_runtime_init_stream();

    /* ###### Loop functions ###### */

    /**
     * @brief   Call this function periodically in the main loop to stream audio
     * data over the network.
     *
     * @return  void
     */
    void call_runtime_stream_loop_update();

#if ROOMIE_AUDIO_TIMING_DEBUG
    /**
     * @brief   Temporary bring-up instrumentation: total time (microseconds)
     * spent blocked inside audio_io_read_frame()/audio_io_write_frame()
     * during the most recently completed call_runtime_stream_loop_update()
     * pass -- i.e. time waiting on the mic/speaker's natural DMA sample rate,
     * not real CPU work. Compiled out when ROOMIE_AUDIO_TIMING_DEBUG=0.
     *
     * @return  Microseconds spent in DMA-blocking calls during the last pass.
     */
    int64_t call_runtime_get_last_stream_dma_us();
#endif

    /**
     * @brief   Call this function periodically in the main loop to expose an
     * incoming call.
     *
     * @return  void
     */
    void call_runtime_incoming_loop_update();

    /**
     * @brief   Call this function periodically in the main loop to expose an
     * outgoing call.
     *
     * @return  void
     */
    void call_runtime_outgoing_loop_update();

    /**
     * @brief   Call this function periodically in ready state to play queued
     * one-shot tones.
     *
     * @return  void
     */
    void call_runtime_ready_loop_update();

    /**
     * @brief   Starts notify tone playback in notify state.
     *
     * Rewinds notify file to offset 0 before playback starts.
     *
     * @return  CALL_RUNTIME_OK on success, CALL_RUNTIME_ERROR on failure.
     */
    int call_runtime_start_notify_tone();

    /**
     * @brief   Updates notify tone playback by one frame.
     *
     * @return  AUDIO_PLAYBACK_OK while still playing,
     *          AUDIO_PLAYBACK_EOF when playback has finished,
     *          AUDIO_PLAYBACK_ERROR on playback error.
     */
    int call_runtime_notify_loop_update();

    /**
     * @brief   Stops notify playback and rewinds notify file to offset 0.
     *
     * This guarantees that a retrigger after interruption (e.g. user reject)
     * always starts from the beginning.
     *
     * @return  void
     */
    void call_runtime_stop_notify_tone();

    /* ###### Helper functions ###### */

    /**
     * @brief   Sets and stores the remote IP address within this module.
     *
     * @param[in]   ip  Remote IP address
     *
     * @return  void
     */
    void call_runtime_set_remote_ip(uint32_t ip);

    /**
     * @brief   Clears any residual data in the speaker DMA buffer (e.g. after
     * ringing).
     *
     * @return  void
     */
    void call_runtime_clear_audio_buffers();

    /**
     * @brief   Resets both audio file pointers to the start (for
     * incoming/outgoing tones).
     *
     * @return  void
     */
    void call_runtime_reset_loop_tones();

    /**
     * @brief   Clears queued/active one-shot tones.
     *
     * @return  void
     */
    void call_runtime_cancel_one_shot_tones();

    /**
     * @brief   Resets all playback state (loop tones + one-shot tones).
     *
     * @return  void
     */
    void call_runtime_reset_audio_playback();

    /**
     * @brief   Request one-shot playback of a tone in ready state.
     *
     * @param[in] tone Tone to play once.
     *
     * @return  void
     */
    void call_runtime_request_one_shot_tone(audio_playback_tone_t tone);

#ifdef __cplusplus
}
#endif

#endif /* __CALL_RUNTIME_H__ */
