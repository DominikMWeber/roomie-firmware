/** @file aec.h
 *
 * @brief Acoustic echo cancellation wrapper with a compile-time selectable
 * backend (ROOMIE_AEC_BACKEND):
 * - 0: off (raw mic passthrough), see aec_off.c
 * - 1: ESP-SR (esp_aec.h, prebuilt), see aec_esp_sr.c
 * (SpeexDSP was removed -- see CLAUDE.md "Echo Cancellation".)
 *
 * @note The public API uses an `ec_` prefix rather than `aec_` because
 * ESP-SR's esp_aec.h already exports aec_create()/aec_process()/
 * aec_destroy() and aec_config_t.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __AEC_H__
#define __AEC_H__

/* ###### Includes ###### */
#include "base_log.h"
#include <stdbool.h>
#include <stdint.h>

#if ROOMIE_AEC_BACKEND == 0 // off
// no backend headers
#elif ROOMIE_AEC_BACKEND == 1 // ESP-SR
#include "esp_aec.h"
#else
#error "ROOMIE_AEC_BACKEND must be 0 (off) or 1 (ESP-SR)"
#endif

/* ###### Public defines ###### */
#define EC_OK    0  ///< Simple HAL level error: OK!
#define EC_ERROR -1 ///< Simple HAL level error: ERROR!

#if ROOMIE_AEC_BACKEND == 0
#define EC_BACKEND_NAME "off" ///< Backend name for log output
#else
#define EC_BACKEND_NAME "esp-sr" ///< Backend name for log output
#endif

/* ###### Public variables and structs ###### */

/**
 * @brief Struct for configuring the AEC instance.
 */
typedef struct
{
    int frame_size;     ///< Samples per frame processed by ec_process() (e.g.
                        ///< AUDIO_FRAME_SAMPLES).
    int sample_rate_hz; ///< Sample rate of frame_size (e.g.
                        ///< AUDIO_FRAME_SAMPLE_RATE_HZ).
#if ROOMIE_AEC_BACKEND == 1
    int filter_length; ///< Echo tail length in frames (ESP-SR recommends 4),
                       ///< not samples. Ignored by VOIP modes.
    aec_mode_t mode;   ///< ESP-SR AEC mode (e.g. AEC_MODE_VOIP_LOW_COST).
                       ///< VOIP modes include a fixed, non-configurable
                       ///< NLP (residual echo suppression).
#endif
    base_log_t log; ///< Logging interface, provided by application code

} ec_config_t;

/**
 * @brief Struct for handling the AEC instance.
 */
typedef struct
{
#if ROOMIE_AEC_BACKEND == 1
    aec_handle_t* handle;  ///< ESP-SR AEC instance.
    int16_t*      mic_buf; ///< Aligned copy of mic_in (ESP-SR needs aligned,
                           ///< non-const buffers).
    int16_t*      ref_buf; ///< Aligned copy of far_end_ref.
    int16_t*      out_buf; ///< Aligned output buffer.
#endif
    int        frame_size;  ///< Samples per frame, copied from config at open.
    base_log_t log;         ///< Logging interface, provided by application code
    bool       initialized; ///< Initialization state flag

} ec_t;

/* ###### Public functions ###### */

/**
 * @brief   Opens and configures the AEC instance.
 *
 * @param[out]  dev     AEC instance struct
 * @param[in]   cfg     Configuration struct
 *
 * @return  Error code (0 or -1)
 */
int ec_open(ec_t* dev, const ec_config_t* cfg);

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
int ec_process(ec_t* dev, const int16_t* mic_in, const int16_t* far_end_ref,
               int16_t* out);

/**
 * @brief   Closes the AEC instance and releases its backend state.
 *
 * @param[out]  dev AEC instance struct
 */
void ec_close(ec_t* dev);

#endif /* __AEC_H__ */

/*** end of file ***/
