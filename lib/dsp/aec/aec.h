/** @file aec.h
 *
 * @brief Acoustic echo cancellation wrapper around SpeexDSP (mdf.c +
 * preprocess.c).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __AEC_H__
#define __AEC_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Includes ###### */
#include "base_log.h"
#include "speexdsp/speex/speex_echo.h"
#include "speexdsp/speex/speex_preprocess.h"
#include <stdbool.h>
#include <stdint.h>

/* ###### Public defines ###### */
#define AEC_OK    0  ///< Simple HAL level error: OK!
#define AEC_ERROR -1 ///< Simple HAL level error: ERROR!

    /* ###### Public variables and structs ###### */

    /**
     * @brief Struct for configuring the AEC instance.
     */
    typedef struct
    {
        int frame_size; ///< Samples per frame processed by aec_process() (e.g.
                        ///< AUDIO_FRAME_SAMPLES).
        int sample_rate_hz; ///< Sample rate of frame_size (e.g.
                            ///< AUDIO_FRAME_SAMPLE_RATE_HZ).
        int filter_length;  ///< Echo tail length in samples the adaptive filter
                            ///< can cancel (~100-500ms of audio, per SpeexDSP
                            ///< docs).
        bool enable_residual_suppression; ///< Also run speex_preprocess
                                          ///< (denoise/AGC/VAD disabled) linked
                                          ///< to the echo state for residual
                                          ///< echo suppression on top of MDF.
        base_log_t log; ///< Logging interface, provided by application code

    } aec_config_t;

    /**
     * @brief Struct for handling the AEC instance.
     */
    typedef struct
    {
        SpeexEchoState*
            echo_state; ///< SpeexDSP echo canceller state (MDF algorithm).
        SpeexPreprocessState*
            preprocess_state; ///< SpeexDSP preprocess state, NULL if residual
                              ///< suppression disabled.
        int frame_size; ///< Samples per frame, copied from config at open.
        base_log_t log; ///< Logging interface, provided by application code
        bool       initialized; ///< Initialization state flag

    } aec_t;

    /* ###### Public functions ###### */

    /**
     * @brief   Opens and configures the AEC instance.
     *
     * @param[out]  dev     AEC instance struct
     * @param[in]   cfg     Configuration struct
     *
     * @return  Error code (0 or -1)
     */
    int aec_open(aec_t* dev, const aec_config_t* cfg);

    /**
     * @brief   Runs one frame of echo cancellation (and, if enabled, residual
     * echo suppression).
     *
     *          NOTE: far_end_ref must be time-aligned with mic_in, i.e. it must
     * be the speaker signal that was playing (delayed by however long it takes
     * to reach the mic acoustically plus any I/O buffering) when mic_in was
     * captured. The adaptive filter (filter_length) can absorb moderate
     * misalignment and slow drift, but not an unbounded or wildly varying
     * delay.
     *
     * @param[in]   dev             AEC instance struct
     * @param[in]   mic_in          frame_size samples, freshly captured mic
     * frame (near-end + echo)
     * @param[in]   far_end_ref     frame_size samples, time-aligned reference
     * of what was sent to the speaker
     * @param[out]  out             frame_size samples, echo-cancelled (and
     * optionally residual-suppressed) output
     *
     * @return  Error code (0 or -1)
     */
    int aec_process(aec_t* dev, const int16_t* mic_in,
                    const int16_t* far_end_ref, int16_t* out);

    /**
     * @brief   Closes the AEC instance and releases its SpeexDSP states.
     *
     * @param[out]  dev AEC instance struct
     */
    void aec_close(aec_t* dev);

#ifdef __cplusplus
}
#endif

#endif /* __AEC_H__ */

/*** end of file ***/
